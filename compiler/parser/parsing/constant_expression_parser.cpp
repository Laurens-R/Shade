//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "constant_expression_parser.hpp"

#include "../../lang/ops_and_actions.hpp"
#include "../../lang/spelling.hpp"
#include "../../lang/symbol_utils.hpp"
#include "../../lexer/token_kind.hpp"
#include "../../meta/program_structure.hpp"

#include "expression_parser.hpp"
#include "type_expression_parser.hpp"

namespace shade {
    std::optional<size_t> constant_expression_parser::find_end_of_name_in_list(const std::vector<language_token> &tokens, const token_part &expression, const size_t name_index) {
        if (!token_utils::is_identifier(tokens[name_index])) {
            return std::nullopt;
        }

        const size_t next_index = name_index + 1;
        const bool has_operator = next_index < expression.end_token_index && tokens[next_index].kind == token_kind::symbol && is_assignment_operation(get_operation_from_token(tokens[next_index]));

        if (has_operator && name_index > expression.from_token_index) {
            const auto &previous_token = tokens[name_index - 1];
            const bool is_field = previous_token.has_spelling(spelling::scopes::begin_body) || previous_token.has_spelling(spelling::functions::func_argument_separator);

            return is_field ? std::optional(next_index) : std::nullopt;
        }

        const auto type_end = type_expression_parser::find_end(tokens, name_index, expression.end_token_index - 1);
        const bool is_struct = type_end && *type_end < expression.end_token_index && tokens[*type_end].has_spelling(spelling::scopes::begin_body);

        return is_struct ? type_end : std::nullopt;
    }

    bool constant_expression_parser::check_names(const std::vector<language_token> &tokens, const token_part &expression, const bool can_have_lists, compile_context &context) {
        size_t token_index = expression.from_token_index;

        while (token_index < expression.end_token_index) {
            const auto &token = tokens[token_index];

            if (token.kind != token_kind::name || symbol_utils::is_bool(token.text) || token.has_spelling(spelling::variables::literal_null)) {
                ++token_index;
                continue;
            }

            const auto end_of_name = can_have_lists ? find_end_of_name_in_list(tokens, expression, token_index) : std::nullopt;

            if (!end_of_name) {
                context.log_error(token.line, token.column, "Expected a constant expression. Only literals and calculations with them can be used; the names of constants and enum values are not supported yet.");
                return false;
            }

            token_index = *end_of_name;
        }

        return true;
    }

    ast_node constant_expression_parser::parse(const std::vector<language_token> &tokens, const token_part &expression, compile_context &context) {
        if (!check_names(tokens, expression, false, context)) {
            return expression_parser::create_error_node();
        }

        //there are no names in the expression, so it does not matter where they would be looked up
        return expression_parser::parse_sub_expression(tokens, expression.from_token_index, expression.end_token_index - 1, host_type::module, context.get_program_structure().get_global_module(), context);
    }

    ast_node constant_expression_parser::parse_default_value(const std::vector<language_token> &tokens, const token_part &expression, const type_expression &type, const host_type host_environment_type, void *host_environment, compile_context &context) {
        if (!check_names(tokens, expression, true, context)) {
            return expression_parser::create_error_node();
        }

        return expression_parser::parse_for_type(tokens, expression, type, host_environment_type, host_environment, context);
    }
} // shade
