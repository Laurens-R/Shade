//
// Created by Laurens Ruijtenberg on 22/12/2026.
//

#include "lambda_parser.hpp"

#include <format>
#include <memory>
#include <string_view>

#include <shared/spelling.hpp>

#include "../../ast/variable_identity.hpp"
#include "../../meta/definition_builder.hpp"
#include "../../meta/generated_origin.hpp"
#include "../../meta/module_definition.hpp"
#include "../../meta/program_structure.hpp"
#include "../../meta/type_error.hpp"
#include "../../meta/type_expression.hpp"
#include "../scanning/parse_methods.hpp"
#include "../scanning/range_keys.hpp"
#include "../scanning/range_scanner.hpp"

#include "body_parser.hpp"
#include "expression_parser.hpp"
#include "function_parser.hpp"

namespace shade {
    namespace {
        //these names cannot be written in the source, so nothing can conflict with them
        constexpr std::string_view release_field_name = "<release>";
        constexpr std::string_view call_method_name = "<call>";

        /// Always returns false, so that it can be used as the result of the caller.
        bool log_error(const language_token &token, const cstring &message, compile_context &context) {
            context.log_error(token.position, message);
            return false;
        }
    }

    bool lambda_parser::is_lambda(const std::vector<language_token> &tokens, const size_t token_index, const size_t last_token_index) {
        const auto &token = tokens[token_index];

        if (token.has_spelling(spelling::functions::lambda_begin_capture) || token.has_spelling(spelling::types::dynamic_array)) {
            return true;
        }

        if (!token.has_spelling(spelling::functions::begin_arguments)) {
            return false;
        }

        const auto parameter_range = parse_methods::get_instance().function_arguments.try_capture(tokens, token_index, last_token_index).get_captured_range(range_keys::function_arguments);

        if (!parameter_range || parameter_range->to_token_index >= last_token_index) {
            return false;
        }

        const auto &next_token = tokens[parameter_range->to_token_index + 1];

        return next_token.has_spelling(spelling::functions::func_return_type) || next_token.has_spelling(spelling::functions::begin_body);
    }

    std::optional<code_host> lambda_parser::get_surroundings(const function_definition &function) {
        const auto &origin = function.get_generated_origin();

        if (!origin || origin->kind != generated_kind::lambda) {
            return std::nullopt;
        }

        if (origin->surrounding_function == nullptr) {
            return code_host{.type = host_type::module_block, .environment = function.related_module};
        }

        //the meta layer never changes the surrounding function, but a lambda around this one can still capture something
        return code_host{.type = host_type::function, .environment = const_cast<function_definition *>(origin->surrounding_function)};
    }

    variable_definition *lambda_parser::add_field(function_definition &lambda, const cstring &name, const ast_node &value, const capture_kind kind, const size_t token_index, const language_token &token, compile_context &context) {
        auto field_type = type_checker(context.get_program_structure()).get_captured_type(kind, value);

        if (!field_type && field_type.error().reason != type_error_reason::depends_on_generic) {
            log_error(token, field_type.error().get_message(), context);
            return nullptr;
        }

        if (!field_type) {
            field_type = type_expression::create_unknown(token_index, token_index + 1);
            field_type->is_ref = kind != capture_kind::copy;
        }

        //the node of the captured value is made later, and belongs to this token
        field_type->token_index_from = token_index;
        field_type->token_index_to = token_index + 1;

        auto &field = definition_builder::add_field(*lambda.related_type, name, *field_type);

        if (field_type->is_valid && field_type->is_ref) {
            const auto surroundings = *get_surroundings(lambda);
            const auto *const surrounding_function = surroundings.type == host_type::function ? static_cast<const function_definition *>(surroundings.environment) : nullptr;
            const auto &value_type = *value.related_type_expression;
            field.refers_to_plain_variable = (!value_type.is_ref && !value_type.is_ptr()) || type_checker::refers_to_plain_variable(value, surrounding_function);
        }

        return &field;
    }

    variable_definition *lambda_parser::capture(function_definition &lambda, const cstring &name, const std::vector<language_token> &tokens, const size_t token_index, compile_context &context) {
        const auto &token = tokens[token_index];
        auto &type = *lambda.related_type;

        //with a capture list, all fields are known before the body is parsed
        if (type.are_fields_known) {
            log_error(token, cstring(std::format("`{}` is not in the capture list.", name.to_c_string())), context);
            return nullptr;
        }

        const auto surroundings = *get_surroundings(lambda);
        const auto variable = expression_parser::find_variable_around_lambda(name, surroundings, context);
        const auto value = variable ? expression_parser::create_captured_value(*variable, tokens, token_index, surroundings, context) : std::nullopt;

        return value ? add_field(lambda, name, *value, capture_kind::automatic, token_index, token, context) : nullptr;
    }

    variable_definition *lambda_parser::capture_this(function_definition &lambda, const std::vector<language_token> &tokens, const size_t token_index, compile_context &context) {
        const auto &token = tokens[token_index];
        auto &type = *lambda.related_type;

        if (auto *const field = type.find_field(spelling::structs::keyword_this)) {
            return field;
        }

        if (type.are_fields_known) {
            log_error(token, cstring(std::format("`{}` is not in the capture list. Add `{} {}`.", spelling::structs::keyword_this, spelling::types::keyword_reference, spelling::structs::keyword_this)), context);
            return nullptr;
        }

        const auto value = expression_parser::create_captured_this(tokens, token_index, *get_surroundings(lambda), context);

        return value ? add_field(lambda, spelling::structs::keyword_this, *value, capture_kind::reference, token_index, token, context) : nullptr;
    }

    bool lambda_parser::parse_capture(const std::vector<language_token> &tokens, const token_part &part, function_definition &lambda, const code_host &surroundings, compile_context &context) {
        const auto get_expected_name_message = [] { return cstring(std::format("Expected the name of a variable, with or without `{}`.", spelling::types::keyword_reference)); };

        const auto &first_token = tokens[part.from_token_index];

        if (part.is_empty()) {
            return log_error(first_token, get_expected_name_message(), context);
        }

        if (first_token.has_spelling(spelling::variables::move_assignment)) {
            return log_error(first_token, "A variable cannot be moved into a lambda.", context);
        }

        const bool is_reference = first_token.has_spelling(spelling::types::keyword_reference);
        const size_t name_index = part.from_token_index + (is_reference ? 1 : 0);
        const bool is_single_token = name_index + 1 == part.end_token_index;
        const bool is_this = is_single_token && tokens[name_index].has_spelling(spelling::structs::keyword_this);

        if (is_this && !is_reference) {
            return log_error(first_token, cstring(std::format("`{}` can only be captured by reference. Write `{} {}`.", spelling::structs::keyword_this, spelling::types::keyword_reference, spelling::structs::keyword_this)), context);
        }

        if (!is_single_token || (!is_this && !token_utils::is_identifier(tokens[name_index]))) {
            return log_error(first_token, get_expected_name_message(), context);
        }

        const auto &name_token = tokens[name_index];
        const auto &name = name_token.text;
        const auto log_name_error = [&name_token, &name, &context](const std::string_view message) {
            return log_error(name_token, cstring(std::format("`{}` {}", name.to_c_string(), message)), context);
        };

        if (lambda.related_type->find_field(name) != nullptr) {
            return log_name_error("is captured twice.");
        }

        if (is_this) {
            return capture_this(lambda, tokens, name_index, context) != nullptr;
        }

        const auto variable = expression_parser::find_variable_around_lambda(name, surroundings, context);

        if (!variable) {
            return log_name_error("is not a variable, parameter or field that can be used around this lambda.");
        }

        if (variable->is_constant()) {
            return log_name_error("is a constant, so it can be used without capturing it.");
        }

        if (is_reference && variable->is_in_module()) {
            return log_name_error("is a variable of a module, so it can be used directly. Only a copy can be captured.");
        }

        if (!expression_parser::check_captured_variable(*variable, tokens, name_index, surroundings, context)) {
            return false;
        }

        const auto value = expression_parser::create_captured_value(*variable, tokens, name_index, surroundings, context);

        return value && add_field(lambda, name, *value, is_reference ? capture_kind::reference : capture_kind::copy, name_index, name_token, context) != nullptr;
    }

    bool lambda_parser::parse_capture_list(const std::vector<language_token> &tokens, const parsed_range &list_range, function_definition &lambda, const code_host &surroundings, compile_context &context) {
        const token_part list = {list_range.from_token_index + 1, list_range.to_token_index};

        if (list.is_empty()) {
            return true;
        }

        bool is_valid = true;

        for (const auto &part : token_utils::split_outside_brackets(tokens, list, spelling::functions::func_argument_separator)) {
            is_valid = parse_capture(tokens, part, lambda, surroundings, context) && is_valid;
        }

        return is_valid;
    }

    bool lambda_parser::parse_signature(const std::vector<language_token> &tokens, const parsed_ranges &ranges, function_definition &lambda, const code_host &surroundings, compile_context &context) {
        const auto parameter_range = *ranges.get_captured_range(range_keys::function_arguments);
        const token_part parameters = {parameter_range.from_token_index + 1, parameter_range.to_token_index};
        bool is_valid = true;

        for (const auto &part : parameters.is_empty() ? std::vector<token_part>{} : function_parser::split_arguments(tokens, parameters)) {
            const auto assignments = token_utils::find_assignments(tokens, part, bracket_kinds::including_generics);
            const bool has_default_value = !assignments.empty() && assignments.front() > part.from_token_index;
            const token_part declaration = {part.from_token_index, has_default_value ? assignments.front() : part.end_token_index};

            if (!function_parser::parse_argument(tokens, declaration, context, lambda, surroundings)) {
                is_valid = false;
                continue;
            }

            const auto &parameter = lambda.arguments.back();
            const auto &name_token = tokens[parameter.type.token_index_to];

            if (lambda.related_type->find_field(parameter.name) != nullptr || expression_parser::is_name_used_around_lambda(parameter.name, surroundings)) {
                is_valid = log_error(name_token, expression_parser::name_in_use_message, context);
            } else if (has_default_value) {
                is_valid = log_error(tokens[assignments.front()], "A parameter of a lambda cannot have a default value.", context);
            }
        }

        if (const auto return_type_range = ranges.get_captured_range(range_keys::function_return_type)) {
            is_valid = function_parser::parse_return_type(tokens, *return_type_range, context, lambda, surroundings) && is_valid;
        }

        return is_valid;
    }

    void lambda_parser::add_captured_values(ast_node &node, const std::vector<language_token> &tokens, type_definition &type, const code_host &surroundings, compile_context &context) {
        for (auto &field : type.fields) {
            if (field.name == release_field_name) {
                continue;
            }

            auto &field_type = field.type_declaration;
            const size_t token_index = field_type.token_index_from;
            const bool is_this = field.name == spelling::structs::keyword_this;
            const auto variable = is_this ? std::nullopt : expression_parser::find_variable_around_lambda(field.name, surroundings, context);
            const auto value = is_this ? expression_parser::create_captured_this(tokens, token_index, surroundings, context) : expression_parser::create_captured_value(*variable, tokens, token_index, surroundings, context);

            ast_node field_node;
            field_node.type = ast_node_types::variable_reference;
            field_node.token = &tokens[token_index];
            field_node.value = field.name;
            field_node.variable = variable_identity::create_field(field.index);

            if (field_type.is_valid) {
                field_node.related_type_expression = &field_type;
                field_node.related_type = field_type.type;
            }

            ast_node assignment_node;
            assignment_node.type = ast_node_types::assignment;
            assignment_node.token = &tokens[token_index];
            assignment_node.value = field_type.is_ref || field_type.is_ptr() ? spelling::variables::reference_assignment : spelling::variables::assignment;
            assignment_node.set_left_node(field_node);
            assignment_node.set_right_node(*value);
            node.add_argument_node(assignment_node);
        }
    }

    std::optional<size_t> lambda_parser::parse(ast_node &node, const std::vector<language_token> &tokens, const size_t from_token_index, const size_t last_token_index, const code_host &surroundings, compile_context &context) {
        const auto &first_token = tokens[from_token_index];
        const auto ranges = parse_methods::get_instance().lambdas.try_capture(tokens, from_token_index, last_token_index);
        const auto body_range = ranges.get_captured_range(range_keys::lambda_body);
        const auto list_range = ranges.get_captured_range(range_keys::lambda_capture_list);
        const bool has_empty_list = ranges.contains_key(range_keys::lambda_empty_capture_list);

        if (!ranges.matched || !body_range || (list_range && has_empty_list)) {
            log_error(first_token, cstring(std::format("Expected a lambda. Check for a missing `{}` or body.", spelling::groups::end_group)), context);
            return std::nullopt;
        }

        const size_t earlier_error_count = context.get_errors().size();
        const auto *const surrounding_function = surroundings.type == host_type::function ? static_cast<const function_definition *>(surroundings.environment) : nullptr;
        const auto &module = expression_parser::get_host_module(surroundings.type, surroundings.environment, context);

        definition_builder builder(context.get_program_structure());
        auto &type = builder.create_struct({.kind = generated_kind::lambda, .position = first_token.position, .surrounding_function = surrounding_function}, module);
        definition_builder::add_field(type, release_field_name, {.pointer_count = 1});

        //a method is registered with its complete signature, so this one only exists until that is known
        auto signature = function_definition::create(call_method_name, true);
        signature.related_module = type.related_module;
        signature.related_type = &type;

        const bool is_capture_list_valid = !list_range || parse_capture_list(tokens, *list_range, signature, surroundings, context);

        if (!parse_signature(tokens, ranges, signature, surroundings, context)) {
            return std::nullopt;
        }

        auto &method = builder.add_method(type, call_method_name, signature.arguments, signature.return_type);

        if (!is_capture_list_valid) {
            return std::nullopt;
        }

        const bool has_capture_list = list_range || has_empty_list;

        //the body cannot capture anything else
        if (has_capture_list) {
            definition_builder::complete(type);
        }

        const auto body = range_scanner::scan_body(tokens, body_range->from_token_index, body_range->to_token_index, context);
        const auto &last_token = tokens[body_range->to_token_index];
        method.end_of_body = last_token.position;
        method.range = {.start = first_token.position, .end = last_token.position};
        method.ast = std::make_shared<std::vector<ast_node>>(body_parser::parse_body(body, tokens, context, host_type::function, &method, false));

        if (!has_capture_list) {
            definition_builder::complete(type);
        }

        if (context.get_errors().size() != earlier_error_count) {
            return std::nullopt;
        }

        node.type = ast_node_types::lambda;
        node.value = cstring::empty();
        node.related_function_definition = &method;
        node.owned_type_expression = std::make_shared<type_expression>(method.get_type());
        node.related_type_expression = node.owned_type_expression.get();
        add_captured_values(node, tokens, type, surroundings, context);

        return body_range->to_token_index + 1;
    }
} // shade
