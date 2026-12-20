//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_CONSTANT_EXPRESSION_PARSER_HPP
#define SHADE_CONSTANT_EXPRESSION_PARSER_HPP

#include <vector>

#include "../../ast/ast_node.hpp"
#include "../../compile_context.hpp"
#include "../../lexer/language_token.hpp"

#include "token_utils.hpp"

namespace shade {
    /// Expressions of which the compiler must be able to calculate the value, such as the size of an array.
    class constant_expression_parser {
        public:
            /// Parses the expression. The node has the state `compiler_error` if it is invalid or not constant; the error has then been logged.
            static ast_node parse(const std::vector<language_token> &tokens, const token_part &expression, compile_context &context);
    };
} // shade

#endif //SHADE_CONSTANT_EXPRESSION_PARSER_HPP
