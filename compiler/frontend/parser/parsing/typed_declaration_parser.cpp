//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "typed_declaration_parser.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <ranges>
#include <string_view>

#include <shared/spelling.hpp>

#include "../../lang/ops_and_actions.hpp"
#include "../../meta/program_structure.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_error.hpp"

#include "constant_expression_parser.hpp"
#include "expression_parser.hpp"
#include "host_type.hpp"
#include "type_expression_parser.hpp"

namespace shade {
    /// Whether the operator can give a new variable, field or parameter its value.
    static bool is_initial_operator(const language_token &token, const declaration_kinds kind) {
        return token.has_spelling(spelling::variables::assignment)
               || token.has_spelling(spelling::variables::reference_assignment)
               || (kind != declaration_kinds::parameter && token.has_spelling(spelling::variables::move_assignment));
    }

    /// Whether a default value can contain a list, a new array, a `sizeof` or a conversion to an alias, so that it needs the contents of other structs. One with a SIMD type is parsed at the same moment, because only `parse_default_value` accepts a type.
    static bool must_be_parsed_later(const std::vector<language_token> &tokens, const token_part &value) {
        return std::ranges::any_of(std::views::iota(value.from_token_index, value.end_token_index), [&tokens, &value](const size_t token_index) {
            const size_t next_index = token_index + 1;

            //the name of a generic alias ends with its arguments
            const bool can_be_type = token_utils::is_identifier(tokens[token_index]) || tokens[token_index].has_spelling(spelling::generics::generic_end);

            if (can_be_type && next_index < value.end_token_index && tokens[next_index].has_spelling(spelling::functions::begin_arguments)) {
                return true;
            }

            return std::ranges::any_of(std::array{spelling::scopes::begin_body, spelling::types::array_index_begin, spelling::types::dynamic_array, spelling::functions::keyword_sizeof, spelling::types::simd_128, spelling::types::simd_256}, [&tokens, token_index](const std::string_view spelling) {
                return tokens[token_index].has_spelling(spelling);
            });
        });
    }

    bool typed_declaration_parser::check_name(const std::vector<language_token> &tokens, const type_expression &type, const token_part &part, const declaration_kinds kind, compile_context &context) {
        const auto log_error = [&tokens, &context](const size_t token_index, const std::string_view message) {
            context.log_error(tokens[token_index].position, message);
            return false;
        };

        const size_t name_index = type.token_index_to;

        if (name_index >= part.end_token_index) {
            return log_error(part.from_token_index, "Expected a name after the type.");
        }

        if (!token_utils::is_identifier(tokens[name_index])) {
            return log_error(name_index, "Invalid name. Expected an identifier.");
        }

        const size_t next_index = name_index + 1;

        if (next_index != part.end_token_index && !is_initial_operator(tokens[next_index], kind)) {
            return log_error(next_index, kind == declaration_kinds::parameter
                                             ? std::format("Unexpected token after the name. Only `{}` or `{}` with a value can follow it.", spelling::variables::assignment, spelling::variables::reference_assignment)
                                             : std::format("Unexpected token after the name. Only `{}`, `{}` or `{}` with a value can follow it.", spelling::variables::assignment, spelling::variables::reference_assignment, spelling::variables::move_assignment));
        }

        return true;
    }

    bool typed_declaration_parser::check_default_value(const std::vector<language_token> &tokens, const type_expression &type, const std::shared_ptr<ast_node> &default_value, const bool is_parameter, compile_context &context) {
        //an error in the template has already been logged, and must not be repeated for each instance
        if (default_value == nullptr || default_value->node_state != ast_node_state::ok) {
            return true;
        }

        //a value that needs other structs is checked when it has been parsed
        if (default_value->token == nullptr) {
            return true;
        }

        //the name follows the type, and the operator follows the name
        const auto &operator_token = tokens[type.token_index_to + 1];
        const auto result = type_checker::check_assignment(get_operation_from_token(operator_token), type, *default_value, true, is_parameter);

        if (result || result.error().reason == type_error_reason::depends_on_generic) {
            return true;
        }

        context.log_error(operator_token.position, result.error().get_message());

        return false;
    }

    std::optional<ast_node> typed_declaration_parser::parse_default_list(const std::vector<language_token> &tokens, const type_expression &type, const std::shared_ptr<ast_node> &default_value, const size_t declaration_end_token_index, const host_type host_environment_type, void *host_environment, compile_context &context) {
        if (default_value == nullptr || default_value->node_state != ast_node_state::ok) {
            return std::nullopt;
        }

        //the name and the operator are between the type and the value
        const token_part value_part = {type.token_index_to + 2, declaration_end_token_index};

        if (!must_be_parsed_later(tokens, value_part)) {
            return std::nullopt;
        }

        const auto value = std::make_shared<ast_node>(constant_expression_parser::parse_default_value(tokens, value_part, type, host_environment_type, host_environment, context));

        return check_default_value(tokens, type, value, host_environment_type != host_type::type, context) ? *value : expression_parser::create_error_node();
    }

    typed_declaration_parser::typed_declaration typed_declaration_parser::parse(const std::vector<language_token> &tokens, const token_part &part, const declaration_kinds kind, compile_context &context, const cstring &module_path, const generic_scope &generics, const std::optional<code_host> &host) {
        typed_declaration declaration = {.type = type_expression::create_unknown(part.from_token_index, part.end_token_index)};

        if (part.is_empty()) {
            const auto &token = tokens[part.end_token_index];
            context.log_error(token.position, "Expected a type and a name.");
            return declaration;
        }

        const size_t last_token_index = part.end_token_index - 1;
        const bool is_type_inferred = tokens[part.from_token_index].has_spelling(spelling::variables::keyword_auto_type);
        const auto type = type_expression_parser::parse(tokens, part.from_token_index, last_token_index, context, module_path, generics, host);

        if (type) {
            //the type expression parser has already logged what is wrong with the type itself
            declaration.is_valid = check_name(tokens, *type, part, kind, context) && type->is_valid;
        } else {
            const auto &token = tokens[part.from_token_index];
            context.log_error(token.position, is_type_inferred
                                                            ? cstring(std::format("`{}` can only be used for a variable. Write the type of a field or parameter.", spelling::variables::keyword_auto_type))
                                                            : "Expected a type and a name, but this is not a known type.");
        }

        const size_t end_of_type = is_type_inferred ? part.from_token_index + 1 : type_expression_parser::find_end(tokens, part.from_token_index, last_token_index).value_or(part.end_token_index);
        const size_t name_index = type ? type->token_index_to : end_of_type;
        declaration.type = type && type->is_valid ? *type : type_expression::create_unknown(part.from_token_index, name_index);

        if (name_index >= part.end_token_index || !token_utils::is_identifier(tokens[name_index])) {
            return declaration;
        }

        declaration.name = tokens[name_index].text;
        declaration.name_token_index = name_index;

        const size_t next_index = name_index + 1;

        if (next_index == part.end_token_index || !is_initial_operator(tokens[next_index], kind)) {
            return declaration;
        }

        const token_part value_part = {next_index + 1, part.end_token_index};

        if (must_be_parsed_later(tokens, value_part)) {
            declaration.default_value = std::make_shared<ast_node>();
            return declaration;
        }

        //the only names in this value are those of enums and their values, and of constants
        declaration_scope scope = {.module = context.get_program_structure().get_module_definition(module_path), .generics = generics};
        const auto value = constant_expression_parser::parse(tokens, value_part, {.type = host_type::declaration, .environment = &scope}, context);
        const bool is_constant = value.node_state != ast_node_state::ok || constant_expression_parser::check_value(value, context);
        declaration.default_value = std::make_shared<ast_node>(is_constant ? value : expression_parser::create_error_node());

        if (!check_default_value(tokens, declaration.type, declaration.default_value, kind == declaration_kinds::parameter, context)) {
            declaration.default_value = std::make_shared<ast_node>(expression_parser::create_error_node());
        }

        declaration.is_valid = declaration.is_valid && declaration.default_value->node_state == ast_node_state::ok;

        return declaration;
    }
} // shade
