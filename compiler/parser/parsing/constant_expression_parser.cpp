//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "constant_expression_parser.hpp"

#include <cstddef>

#include "../../lang/spelling.hpp"
#include "../../lang/symbol_utils.hpp"
#include "../../lexer/token_kind.hpp"
#include "../../meta/program_structure.hpp"

#include "expression_parser.hpp"
#include "host_type.hpp"

namespace shade {
    ast_node constant_expression_parser::parse(const std::vector<language_token> &tokens, const token_part &expression, compile_context &context) {
        for (size_t token_index = expression.from_token_index; token_index < expression.end_token_index; ++token_index) {
            const auto &token = tokens[token_index];

            if (token.kind != token_kind::name || symbol_utils::is_bool(token.text) || token.has_spelling(spelling::variables::literal_null)) {
                continue;
            }

            context.log_error(token.line, token.column, "Expected a constant expression. Only literals and calculations with them can be used; the names of constants and enum values are not supported yet.");
            return expression_parser::create_error_node();
        }
        //there are no names in the expression, so it does not matter where they would be looked up
        return expression_parser::parse_sub_expression(tokens, expression.from_token_index, expression.end_token_index - 1, host_type::module, context.get_program_structure().get_global_module(), context);
    }
} // shade
