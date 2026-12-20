//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_CONSTANT_EXPRESSION_PARSER_HPP
#define SHADE_CONSTANT_EXPRESSION_PARSER_HPP

#include <cstddef>
#include <optional>
#include <vector>

#include "../../ast/ast_node.hpp"
#include "../../compile_context.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/type_expression.hpp"

#include "host_type.hpp"
#include "token_utils.hpp"

namespace shade {
    /// Expressions of which the compiler must be able to calculate the value, such as the size of an array.
    class constant_expression_parser {
        private:
            /// The first token after a name that can be used in a list: that of a field before its value, or of a struct before the `{`. Returns nothing for every other name.
            static std::optional<size_t> find_end_of_name_in_list(const std::vector<language_token> &tokens, const token_part &expression, size_t name_index);

            /// Checks that no names are used, except in a list if that is allowed. Returns false after logging an error.
            static bool check_names(const std::vector<language_token> &tokens, const token_part &expression, bool can_have_lists, compile_context &context);

        public:
            /// Parses the expression. The node has the state `compiler_error` if it is invalid or not constant; the error has then been logged.
            static ast_node parse(const std::vector<language_token> &tokens, const token_part &expression, compile_context &context);

            /// Does the same for a default value that can contain lists, of which the type of the field or parameter determines the type. The host is the struct or function. The contents of all structs must be known before this.
            static ast_node parse_default_value(const std::vector<language_token> &tokens, const token_part &expression, const type_expression &type, host_type host_environment_type, void *host_environment, compile_context &context);
    };
} // shade

#endif //SHADE_CONSTANT_EXPRESSION_PARSER_HPP
