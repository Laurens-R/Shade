//
// Created by Laurens Ruijtenberg on 18/09/2026.
//

#include "function_parser.hpp"

#include <cstddef>
#include <format>
#include <memory>
#include <ranges>

#include <shared/spelling.hpp>

#include "../../ast/ast_node.hpp"
#include "../../lang/symbol_utils.hpp"
#include "../../meta/generic_scope.hpp"
#include "../../meta/module_definition.hpp"
#include "../../meta/program_structure.hpp"
#include "../../meta/source_position.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../scanning/range_keys.hpp"
#include "attributes/external_declaration.hpp"

#include "body_parser.hpp"
#include "generic_parameter_parser.hpp"
#include "instance_parser.hpp"
#include "type_expression_parser.hpp"
#include "typed_declaration_parser.hpp"

namespace shade {
    std::string_view function_parser::get_name_key(const function_kind kind) {
        if (kind == function_kind::constructor) {
            return range_keys::constructor_keyword;
        }
        return kind == function_kind::destructor ? range_keys::destructor_keyword : range_keys::function_name;
    }

    std::string_view function_parser::get_arguments_key(const function_kind kind) {
        if (kind == function_kind::constructor) {
            return range_keys::constructor_arguments;
        }
        return kind == function_kind::destructor ? range_keys::destructor_arguments : range_keys::function_arguments;
    }

    std::string_view function_parser::get_body_key(const function_kind kind) {
        if (kind == function_kind::constructor) {
            return range_keys::constructor_body;
        }
        return kind == function_kind::destructor ? range_keys::destructor_body : range_keys::function_body;
    }

    bool function_parser::validate_function_name(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, function_definition &func) {
        //the name of a constructor or destructor is a keyword, which cannot conflict with another name
        if (func.kind != function_kind::function) {
            return true;
        }

        source_position position;

        if (ranges.contains_key(range_keys::function_name)) {
            const auto range = ranges.get_captured_range(range_keys::function_name).value();
            position = tokens[range.from_token_index].position;
        }

        if (!symbol_utils::is_valid_identifier(func.name)) {
            context.log_error(position, "Invalid function name");
            return false;
        }

        auto &program_structure = context.get_program_structure();

        if (func.is_method) {
            if (func.related_type == nullptr) {
                context.log_error(position, "Could not resolve parent type.");
                return false;
            }

            if (func.related_type->find_field(func.name) != nullptr) {
                context.log_error(position, "Function name conflicts with field in parent scope.");
                return false;
            }
        } else {
            auto *const parent_module = program_structure.get_module_definition(func.parent_path);

            if (parent_module == nullptr) {
                context.log_error(position, "Could not resolve parent module.");
                return false;
            }

            if (parent_module->find_variable(func.name) != nullptr) {
                context.log_error(position, "Function name conflicts with variable in parent scope.");
                return false;
            }
        }

        return true;
    }

    bool function_parser::parse_generic_parameters(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, function_definition &func) {
        const auto generic_range = ranges.get_captured_range(range_keys::function_generic_arguments);

        if (!generic_range) {
            return true;
        }

        return generic_parameter_parser::parse(tokens, *generic_range, context, func.related_module->full_path, func.related_type, func.generic_parameters);
    }

    std::vector<token_part> function_parser::split_arguments(const std::vector<language_token> &tokens, const token_part &arguments) {
        std::vector<token_part> parts;
        size_t from_token_index = arguments.from_token_index;

        while (true) {
            const token_part remaining = {from_token_index, arguments.end_token_index};

            const auto find_separator = [&tokens, &arguments](const token_part &part, const bracket_kinds kinds) {
                const auto positions = token_utils::find_outside_brackets(tokens, part, spelling::functions::func_argument_separator, kinds);
                return positions.empty() ? arguments.end_token_index : positions.front();
            };

            size_t end_token_index = find_separator(remaining, bracket_kinds::including_generics);
            const auto assignments = token_utils::find_assignments(tokens, remaining, bracket_kinds::including_generics);

            //after the operator, a `<` is no longer the start of generic arguments
            if (!assignments.empty() && assignments.front() < end_token_index) {
                end_token_index = find_separator({assignments.front(), arguments.end_token_index}, bracket_kinds::regular);
            }

            parts.push_back({from_token_index, end_token_index});

            if (end_token_index == arguments.end_token_index) {
                return parts;
            }

            from_token_index = end_token_index + 1;
        }
    }

    bool function_parser::has_variable_arguments(const std::vector<language_token> &tokens, const std::vector<token_part> &parts, const function_definition &func) {
        const auto &last_part = parts.back();
        const bool is_only_token = last_part.from_token_index + 1 == last_part.end_token_index && tokens[last_part.from_token_index].has_spelling(spelling::functions::variable_arguments);

        return is_only_token && parts.size() > 1 && external_declaration::has_c_attribute(func);
    }

    bool function_parser::check_external_type(const std::vector<language_token> &tokens, const type_expression &type, const bool is_return_type, const function_definition &func, compile_context &context) {
        if (!type.is_valid || !func.is_external) {
            return true;
        }

        const auto result = type_checker::check_external_type(type, is_return_type, func.is_implemented_in_c());

        if (!result) {
            const auto &token = tokens[type.token_index_from];
            context.log_error(token.position, result.error().get_message());
        }

        return result.has_value();
    }

    bool function_parser::parse_argument(const std::vector<language_token> &tokens, const token_part &argument_part, compile_context &context, function_definition &func, const std::optional<code_host> &host) {
        if (const auto positions = token_utils::find_outside_brackets(tokens, argument_part, spelling::functions::variable_arguments); !positions.empty()) {
            const auto &token = tokens[positions.front()];
            context.log_error(token.position, cstring(std::format("`{}` can only be used for a function with `{}{}`, as the last parameter and after at least one other.", spelling::functions::variable_arguments, spelling::attributes::attr_indicator, spelling::attributes::external_c)));
            func.arguments.push_back({.name = cstring::empty(), .type = type_expression::create_unknown(argument_part.from_token_index, argument_part.from_token_index), .declaration_end_token_index = argument_part.end_token_index});
            return false;
        }

        auto argument = typed_declaration_parser::parse(tokens, argument_part, declaration_kinds::parameter, context, func.related_module->full_path, generic_scope::create(func), host);

        if (!check_external_type(tokens, argument.type, false, func, context)) {
            argument.type = type_expression::create_unknown(argument.type.token_index_from, argument.type.token_index_to);
            argument.is_valid = false;
        }

        const auto &name_token = tokens[argument.name_token_index];
        const bool is_name_in_use = !argument.name.is_empty() && func.find_argument(argument.name) != nullptr;
        //without a valid declaration, it is not certain that there is no default value
        const bool is_default_value_missing = argument.is_valid && argument.default_value == nullptr && !func.arguments.empty() && func.arguments.back().default_value != nullptr;

        if (is_name_in_use) {
            context.log_error(name_token.position, "An argument with this name already exists.");
        } else if (is_default_value_missing) {
            context.log_error(name_token.position, "This argument needs a default value, because the one before it has one.");
        }

        func.arguments.push_back({.name = argument.name, .type = argument.type, .default_value = argument.default_value, .declaration_end_token_index = argument_part.end_token_index, .name_position = argument.name.is_empty() ? source_position() : name_token.position});

        return argument.is_valid && !is_name_in_use && !is_default_value_missing;
    }

    bool function_parser::parse_return_type(const std::vector<language_token> &tokens, const parsed_range &return_type_range, compile_context &context, function_definition &func, const std::optional<code_host> &host) {
        //the last token of the range is the `{` of the body
        const size_t end_token_index = return_type_range.to_token_index;
        const auto &first_token = tokens[return_type_range.from_token_index];

        if (return_type_range.from_token_index == end_token_index) {
            context.log_error(first_token.position, cstring(std::format("Expected a return type after `{}`.", spelling::functions::func_return_type)));
            return false;
        }

        const auto type = type_expression_parser::parse_complete(tokens, {return_type_range.from_token_index, end_token_index}, context, func.related_module->full_path, generic_scope::create(func), host);

        if (!type || !check_external_type(tokens, *type, true, func, context)) {
            return false;
        }

        func.return_type = *type;

        return true;
    }

    bool function_parser::parse_signature(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, function_definition &func) {
        const auto return_type_range = ranges.get_captured_range(range_keys::function_return_type);

        //parsing a function again replaces the earlier result
        func.generic_parameters.clear();
        func.arguments.clear();
        func.clear_variables();
        func.return_type = return_type_range ? type_expression::create_unknown(return_type_range->from_token_index, return_type_range->to_token_index) : type_expression{};
        func.this_type = func.create_this_type();
        func.has_return_type = return_type_range.has_value();
        func.has_variable_arguments = false;
        func.ast = nullptr;
        func.is_signature_valid = validate_function_name(tokens, ranges, context, func) && parse_generic_parameters(tokens, ranges, context, func);

        if (!func.is_signature_valid) {
            return false;
        }

        if (const auto arguments_range = ranges.get_captured_range(get_arguments_key(func.kind))) {
            const token_part arguments = {arguments_range->from_token_index + 1, arguments_range->to_token_index};

            if (func.kind == function_kind::destructor && !arguments.is_empty()) {
                const auto &first_token = tokens[ranges.range_from_index];
                context.log_error(first_token.position, "A destructor cannot have parameters.");
                func.is_signature_valid = false;
            }

            if (!arguments.is_empty()) {
                const auto parts = split_arguments(tokens, arguments);
                func.has_variable_arguments = has_variable_arguments(tokens, parts, func);
                const size_t parameter_count = func.has_variable_arguments ? parts.size() - 1 : parts.size();

                for (const auto &argument : parts | std::views::take(parameter_count)) {
                    func.is_signature_valid = parse_argument(tokens, argument, context, func) && func.is_signature_valid;
                }
            }
        }

        if (return_type_range) {
            func.is_signature_valid = parse_return_type(tokens, *return_type_range, context, func) && func.is_signature_valid;
        }

        func.is_signature_valid = check_c_value_count(tokens, context, func) && func.is_signature_valid;
        func.is_signature_valid = func.is_signature_valid && check_main(tokens, ranges, context, func);

        return true;
    }

    bool function_parser::check_main(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, const function_definition &func) {
        const bool is_main = func.is_main() && !func.is_external;
        const bool has_values = !func.arguments.empty() || !func.generic_parameters.empty() || func.has_return_type;

        if (!is_main || !has_values) {
            return true;
        }

        const auto &name_token = tokens[ranges.get_captured_range(range_keys::function_name)->from_token_index];
        context.log_error(name_token.position, cstring(std::format("The function `{}` in the global module cannot have parameters or a return type. Write `{} {}{}{} {} {}`, and use `{}` for an exit code.", spelling::functions::main_function, spelling::functions::keyword_func, spelling::functions::main_function, spelling::groups::begin_group, spelling::groups::end_group, spelling::scopes::begin_body, spelling::scopes::end_body, spelling::actions::keyword_exit)));

        return false;
    }

    bool function_parser::check_c_value_count(const std::vector<language_token> &tokens, compile_context &context, const function_definition &func) {
        if (!external_declaration::has_c_attribute(func)) {
            return true;
        }

        //only a struct as result needs registers for parameters
        const size_t result_count = type_checker::get_c_value_count(func.return_type);
        size_t count = result_count > 1 ? result_count : 0;

        for (const auto &argument : func.arguments) {
            count += type_checker::get_c_value_count(argument.type);

            if (const auto result = type_checker::check_c_value_count(count); !result) {
                const auto &token = tokens[argument.type.token_index_from];
                context.log_error(token.position, result.error().get_message());
                return false;
            }
        }

        return true;
    }

    bool function_parser::parse_default_lists(const std::vector<language_token> &tokens, compile_context &context, function_definition &func) {
        bool is_valid = true;

        for (auto &argument : func.arguments) {
            if (const auto value = typed_declaration_parser::parse_default_list(tokens, argument.type, argument.default_value, argument.declaration_end_token_index, host_type::function, &func, context)) {
                argument.default_value = std::make_shared<ast_node>(*value);
                is_valid = is_valid && value->node_state == ast_node_state::ok;
            }
        }

        func.is_signature_valid = func.is_signature_valid && is_valid;

        return is_valid;
    }

    void function_parser::parse_body(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, function_definition &func) {
        if (!ranges.contains_key(get_body_key(func.kind))) {
            const auto &first_token = tokens[ranges.range_from_index];
            context.log_error(first_token.position, "Missing body in function definition");
            return;
        }

        if (func.kind == function_kind::constructor && func.related_type != nullptr) {
            for (const auto &field : func.related_type->fields) {
                //a field without a zero value must be assigned in the body, which is not checked here
                if (field.variable_expression == nullptr) {
                    (void) instance_parser::use_zero_value(field.type_declaration, tokens[ranges.range_from_index], &func, context);
                }
            }
        }

        const auto &last_token = tokens[ranges.get_captured_range(get_body_key(func.kind))->to_token_index];
        func.end_of_body = last_token.position;
        func.ast = std::make_shared<std::vector<ast_node>>(body_parser::parse_body(ranges.child_results, tokens, context, host_type::function, &func, false));
    }

    bool function_parser::parse(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, function_definition &func) {
        if (!parse_signature(tokens, ranges, context, func)) {
            return false;
        }

        parse_default_lists(tokens, context, func);
        parse_body(tokens, ranges, context, func);

        return func.is_signature_valid;
    }
} // shade
