//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "instance_parser.hpp"

#include <algorithm>
#include <cstddef>
#include <deque>
#include <expected>
#include <format>
#include <memory>
#include <optional>
#include <ranges>
#include <utility>
#include <vector>

#include <shared/limits.hpp>
#include <shared/utils/cstring.hpp>

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../../generic_use_scope.hpp"
#include "../../meta/constant_evaluator.hpp"
#include "../../meta/function_type.hpp"
#include "../../meta/instance_queue.hpp"
#include "../../meta/program_structure.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_error.hpp"

#include "attributes/alias_attribute.hpp"
#include "constant_expression_parser.hpp"
#include "error_marker.hpp"
#include "expression_parser.hpp"
#include "function_parser.hpp"
#include "struct_parser.hpp"
#include "type_expression_parser.hpp"
#include "typed_declaration_parser.hpp"

namespace shade {
    namespace {
        const std::vector<language_token> &get_tokens(compile_context &context) {
            const auto *const tokens = context.get_program_structure().get_instance_queue().tokens;

            if (tokens == nullptr) {
                throw compiler_exception("instance_parser: the tokens of the generic structs are not known.");
            }

            return *tokens;
        }

        type_definition *take_last(std::vector<type_definition *> &instances) {
            if (instances.empty()) {
                return nullptr;
            }

            auto *const instance = instances.back();
            instances.pop_back();

            return instance;
        }
    }

    void instance_parser::report_too_many_levels(const instance_origin &instance, compile_context &context) {
        //the first names are the shortest, and show best how they keep growing
        const instance_origin *first = instance.needed_by;
        const instance_origin *second = &instance;

        while (first->needed_by != nullptr) {
            second = first;
            first = first->needed_by;
        }

        const generic_use_scope use_scope(context, std::nullopt);
        const auto *const kind = second->is_function ? "functions" : "types";
        context.log_error(instance.first_use, cstring(std::format("`{}` keeps needing new {}, such as `{}`. Generic {} can need each other up to {} levels deep.",
                                                                                                 first->name.to_c_string(), kind, second->name.to_c_string(), kind, limits::maximum_instance_level)));
    }

    bool instance_parser::set_origin(instance_origin &origin, const language_token &token, compile_context &context) {
        origin.first_use = context.get_position_of_use(token);

        const auto &use = context.get_generic_use();

        if (!use) {
            return true;
        }

        auto &queue = context.get_program_structure().get_instance_queue();

        const auto mark_use = [&use, &token, &context] {
            error_marker::mark(use->definition, token.position, get_tokens(context));
        };

        //the error is reported once, at the first use, but this instance cannot be completed either
        if (queue.is_limit_reached) {
            mark_use();
            return false;
        }

        origin.needed_by = use->instance;
        origin.level = use->instance->level + 1;

        if (origin.level > limits::maximum_instance_level || origin.name.length() > limits::maximum_instance_name_length) {
            queue.is_limit_reached = true;
            report_too_many_levels(origin, context);
            mark_use();
            return false;
        }

        return true;
    }

    type_definition *instance_parser::find_or_create(const type_expression &type, const language_token &token, compile_context &context) {
        auto &program_structure = context.get_program_structure();

        if (const auto result = type_checker::check_simd_element(type); !result) {
            context.log_error(token.position, result.error().get_message());
            return nullptr;
        }

        auto instance = type.type->create_instance(type.generic_arguments);

        if (auto *const existing_instance = program_structure.get_type_definition(instance.full_path)) {
            return existing_instance;
        }

        return set_origin(instance.origin, token, context) ? program_structure.add_instance(instance) : nullptr;
    }

    function_definition *instance_parser::find_or_create_function(function_definition &function, const std::vector<type_expression> &generic_arguments, const language_token &token, compile_context &context) {
        auto &program_structure = context.get_program_structure();

        auto instance = function.monomorphize(generic_arguments);
        //instances of different functions can have the same path
        const auto same_path = program_structure.get_function_definitions(instance.full_path);
        const auto existing_instance = std::ranges::find(same_path, &function, &function_definition::generic_function);

        if (existing_instance != same_path.end()) {
            return *existing_instance;
        }

        if (!set_origin(instance.origin, token, context)) {
            return nullptr;
        }

        return function.is_method ? program_structure.add_function_to_type(*function.related_type, instance) : program_structure.add_function_to_module(function.parent_path, instance);
    }

    void instance_parser::use_instances(type_expression &type, const language_token &token, compile_context &context) {
        const auto use_in_part = [&type, &token, &context](type_expression &part) {
            use_instances(part, token, context);
            type.is_valid = type.is_valid && part.is_valid;
        };

        if (type.function != nullptr) {
            function_type function = *type.function;
            std::ranges::for_each(function.parameter_types, use_in_part);
            use_in_part(function.return_type);
            type.function = std::make_shared<const function_type>(std::move(function));
            calculate_sizes(type, token, context);
            return;
        }

        std::ranges::for_each(type.generic_arguments, use_in_part);
        calculate_sizes(type, token, context);

        const bool is_complete = type.is_valid && !type.generic_arguments.empty() && type.type->is_generic_type
                                 && type.generic_arguments.size() == type.type->generics.size()
                                 && std::ranges::none_of(type.generic_arguments, &type_expression::has_generic_parameter);

        if (!is_complete) {
            return;
        }

        auto *const instance = find_or_create(type, token, context);

        if (instance == nullptr) {
            type.is_valid = false;
            return;
        }

        type.type = instance;
        type.generic_arguments.clear();
        fill_instances(context);
    }

    void instance_parser::calculate_sizes(type_expression &type, const language_token &token, compile_context &context) {
        bool is_calculated = false;

        for (auto &part : type.array_parts) {
            if (part.calculation == nullptr || !type.is_valid) {
                continue;
            }

            //the instances of the types in it are needed first
            auto calculation = part.calculation->create_deep_copy();
            constant_evaluator::for_each_size(calculation, [&type, &token, &context](ast_node &size) {
                auto measured_type = *size.measured_type;
                use_instances(measured_type, token, context);
                type.is_valid = type.is_valid && measured_type.is_valid;
                size.measured_type = std::make_shared<type_expression>(measured_type);
            });

            if (!type.is_valid) {
                return;
            }

            if (!constant_evaluator::is_constant(calculation)) {
                part.calculation = std::make_shared<const ast_node>(std::move(calculation));
                continue;
            }

            const auto size = constant_expression_parser::calculate_array_size(get_tokens(context), calculation, token, context);
            part = array_part{.size = size.value_or(0)};
            type.is_valid = size.has_value();
            is_calculated = true;
        }

        if (is_calculated && type.is_valid && !type.has_valid_array_size()) {
            context.log_error(token.position, type_expression_parser::array_too_large_message);
            type.is_valid = false;
        }
    }

    bool instance_parser::validate_type(const type_expression &type, const type_expression &generic_type, const auto &fill_in, compile_context &context) {
        if (type.is_valid || !generic_type.is_valid) {
            return true;
        }

        const std::expected<type_expression, type_error> filled_in_type = fill_in(generic_type);

        if (filled_in_type) {
            return true;
        }

        const auto &token = get_tokens(context)[generic_type.token_index_from];
        context.log_error(token.position, filled_in_type.error().get_message());

        return false;
    }

    void instance_parser::fill_fields(type_definition &instance, compile_context &context) {
        const auto &tokens = get_tokens(context);

        auto contents = instance.generic_type->monomorphize(instance.generic_arguments);

        if (!contents) {
            throw compiler_exception("fill_fields: the generic arguments were not validated.");
        }

        const auto fill_in = [&instance](const type_expression &type) {
            return instance.generic_type->fill_in_generics(type, instance.generic_arguments);
        };

        for (auto &&[field, generic_field] : std::views::zip(contents->fields, instance.generic_type->fields)) {
            auto &type = field.type_declaration;
            const auto &token = tokens[type.token_index_from];
            validate_type(type, generic_field.type_declaration, fill_in, context);
            use_instances(type, token, context);

            if (type.contains_by_value(instance)) {
                context.log_error(token.position, struct_parser::contains_itself_message);
                type = type_expression::create_unknown(type.token_index_from, type.token_index_to);
            }


            if (!typed_declaration_parser::check_default_value(tokens, type, field.variable_expression, false, context)) {
                field.variable_expression = std::make_shared<ast_node>(expression_parser::create_error_node());
            }

            instance.fields.push_back(field);
        }

        if (!instance.generic_type->original_type) {
            return;
        }

        const auto &generic_original_type = *instance.generic_type->original_type;
        auto original_type = generic_original_type;
        original_type.replace_with(fill_in(generic_original_type));
        validate_type(original_type, generic_original_type, fill_in, context);
        use_instances(original_type, tokens[generic_original_type.token_index_from], context);

        if (original_type.is_valid) {
            alias_attribute::complete_instance(tokens, original_type, instance, context);
        }
    }

    void instance_parser::fill_methods(type_definition &instance, compile_context &context) {
        const auto contents = instance.generic_type->monomorphize(instance.generic_arguments);

        if (!contents) {
            throw compiler_exception("fill_methods: the generic arguments were not validated.");
        }

        for (const auto &method : contents->methods) {
            context.get_program_structure().add_function_to_type(instance, method);
        }

        const generic_use_scope use_scope(context, generic_use_scope::create_use(instance));
        alias_attribute::check_methods(instance, context);

        //nothing in the source calls a destructor, so it is checked for every instance
        if (auto *const destructor = instance.find_destructor()) {
            use_function({.function = destructor, .generic_arguments = std::nullopt}, get_tokens(context)[destructor->related_token_capture->range_from_index], nullptr, context);
        }
    }

    void instance_parser::fill_default_lists(type_definition &instance, compile_context &context) {
        //an error in the template, which was parsed later than the fields were copied, has already been logged
        for (auto &&[field, generic_field] : std::views::zip(instance.fields, instance.generic_type->fields)) {
            if (generic_field.variable_expression != nullptr && generic_field.variable_expression->node_state != ast_node_state::ok) {
                field.variable_expression = generic_field.variable_expression;
            }
        }

        const generic_use_scope use_scope(context, generic_use_scope::create_use(instance));
        struct_parser::parse_default_lists(get_tokens(context), context, instance);
    }

    void instance_parser::fill_instances(compile_context &context) {
        auto &queue = context.get_program_structure().get_instance_queue();

        if (queue.is_running || !queue.are_fields_known) {
            return;
        }

        //an instance that is created in the meantime is handled by this loop as well
        queue.is_running = true;

        while (true) {
            if (auto *const instance = take_last(queue.without_fields)) {
                queue.without_layout.push_back(instance);
                queue.without_default_lists.push_back(instance);
                struct_parser::complete_fields(get_tokens(context), *instance, context);
            } else if (auto *const instance_without_layout = take_last(queue.without_layout)) {
                struct_parser::complete_layout(get_tokens(context), *instance_without_layout, context);
            } else if (auto *const instance_without_methods = queue.are_signatures_known ? take_last(queue.without_methods) : nullptr) {
                fill_methods(*instance_without_methods, context);
            } else if (auto *const instance_without_default_lists = queue.are_default_values_known ? take_last(queue.without_default_lists) : nullptr) {
                //a list can use an instance that is new, of which the contents must be known before the rest of the list is checked
                queue.is_running = false;
                fill_default_lists(*instance_without_default_lists, context);
                queue.is_running = true;
            } else {
                break;
            }
        }

        queue.is_running = false;
    }

    function_definition *instance_parser::use_function(const chosen_function &choice, const language_token &token, const function_definition *calling_function, compile_context &context) {
        auto *function = choice.function;
        const bool is_used_by_generic_code = calling_function != nullptr && calling_function->is_generic();

        if (!function->generic_parameters.empty()) {
            const bool is_complete = choice.generic_arguments && std::ranges::none_of(*choice.generic_arguments, &type_expression::has_generic_parameter);

            if (is_used_by_generic_code || !is_complete) {
                return function;
            }

            function = find_or_create_function(*function, *choice.generic_arguments, token, context);

            if (function == nullptr) {
                return nullptr;
            }
        }

        if (function->generic_function == nullptr) {
            return function;
        }

        if (!function->is_signature_complete) {
            function->is_signature_complete = true;
            use_instances(function->return_type, token, context);
            use_instances(function->this_type, token, context);

            for (auto &argument : function->arguments) {
                use_instances(argument.type, token, context);
            }
        }

        if (!function->is_used && !is_used_by_generic_code) {
            function->is_used = true;
            function->first_use = context.get_position_of_use(token);
            context.get_program_structure().get_instance_queue().used_functions.push_back(function);
        }

        return function;
    }

    std::expected<void, type_error> instance_parser::check_constructor_access(const function_definition &constructor, const function_definition *calling_function) {
        if (!constructor.is_private || type_checker::can_access_private(*constructor.related_type, calling_function)) {
            return {};
        }
        return std::unexpected(type_error{.reason = type_error_reason::private_constructor, .type_name = constructor.related_type->full_path});
    }

    std::expected<void, type_error> instance_parser::use_zero_value(const type_expression &type, const language_token &token, const function_definition *calling_function, compile_context &context) {
        const auto constructors = type_checker(context.get_program_structure()).get_zero_value_constructors(type);

        if (!constructors) {
            return std::unexpected(constructors.error());
        }

        for (auto *const constructor : *constructors) {
            if (const auto access = check_constructor_access(*constructor, calling_function); !access) {
                return access;
            }

            use_function({.function = constructor, .generic_arguments = std::nullopt}, token, calling_function, context);
        }

        return {};
    }

    bool instance_parser::validate_signature(const function_definition &function, compile_context &context) {
        const auto &generic_function = *function.generic_function;

        //the arguments of its struct were filled in first, and only the use of this instance shows that the result is needed
        if (generic_function.generic_function != nullptr && !validate_signature(generic_function, context)) {
            return false;
        }

        const auto fill_in = [&function, &generic_function](const type_expression &type) {
            return function.generic_arguments.empty() ? function.related_type->generic_type->fill_in_generics(type, function.related_type->generic_arguments)
                                                      : generic_function.fill_in_generics(type, function.generic_arguments);
        };

        bool is_valid = validate_type(function.return_type, generic_function.return_type, fill_in, context);

        for (const auto &[argument, generic_argument] : std::views::zip(function.arguments, generic_function.arguments)) {
            is_valid = validate_type(argument.type, generic_argument.type, fill_in, context) && is_valid;
            is_valid = typed_declaration_parser::check_default_value(get_tokens(context), argument.type, argument.default_value, true, context) && is_valid;
        }

        return is_valid;
    }

    void instance_parser::parse_used_functions(compile_context &context) {
        auto &used_functions = context.get_program_structure().get_instance_queue().used_functions;
        std::deque<function_definition *> remaining_functions;

        while (true) {
            //the functions that the last body needs come first. Their number could otherwise double at each level, long before the limit is reached
            remaining_functions.insert(remaining_functions.begin(), used_functions.begin(), used_functions.end());
            used_functions.clear();

            if (remaining_functions.empty()) {
                return;
            }

            auto *const function = remaining_functions.front();
            remaining_functions.pop_front();

            //it has taken over the mark of its template: the same error would otherwise be reported for each instance
            if (function->has_errors) {
                continue;
            }

            const generic_use_scope use_scope(context, generic_use_scope::create_use(*function));

            if (validate_signature(*function, context) && function_parser::parse_default_lists(get_tokens(context), context, *function)) {
                function_parser::parse_body(get_tokens(context), *function->related_token_capture, context, *function);
            }
        }
    }
} // shade
