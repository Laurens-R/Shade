//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_CONSTANT_EXPRESSION_PARSER_HPP
#define SHADE_CONSTANT_EXPRESSION_PARSER_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "../../ast/ast_node.hpp"
#include "../../compile_context.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/array_part.hpp"
#include "../../meta/type_expression.hpp"

#include "host_type.hpp"
#include "token_utils.hpp"

namespace shade {
    /// Expressions of which the compiler must be able to calculate the value, such as the size of an array.
    class constant_expression_parser {
        private:
            /// The first token after a name that can be used in a default value: that of a field before its value, of a struct before the `{`, or of what can be a type before a `[`. Returns nothing for every other name.
            static std::optional<size_t> find_end_of_name(const std::vector<language_token> &tokens, const token_part &expression, size_t name_index);

            /// Determines the layout of every struct of which a `sizeof` in the expression gives the size. Returns false if one of the sizes is not known. An error has then been logged.
            static bool complete_sizes(const std::vector<language_token> &tokens, const ast_node &value, compile_context &context);

            /// Checks that no names are used, except those in a `sizeof` and those that a default value can have. Returns false after logging an error.
            static bool check_names(const std::vector<language_token> &tokens, const token_part &expression, bool is_default_value, compile_context &context);

            /// Checks whether a parsed default value is constant: it cannot use a variable, or need a constructor. Returns false after logging an error.
            static bool check_value(const ast_node &value, compile_context &context);

        public:
            /// Parses the size of a fixed array, and calculates it if it does not depend on a generic parameter. The host determines where the names in a `sizeof` are looked up. Returns nothing after logging an error.
            static std::optional<array_part> parse_array_size(const std::vector<language_token> &tokens, const token_part &expression, const code_host &host, compile_context &context);

            /// Calculates the size of a fixed array that has been parsed. The first token is that of the size or the type, where an error is logged if the size is less than 1. Returns nothing after logging an error.
            static std::optional<uint64_t> calculate_array_size(const std::vector<language_token> &tokens, const ast_node &value, const language_token &first_token, compile_context &context);

            /// Parses the expression. The node has the state `compiler_error` if it is invalid or not constant; the error has then been logged.
            static ast_node parse(const std::vector<language_token> &tokens, const token_part &expression, const code_host &host, compile_context &context);

            /// Does the same for a default value that can contain lists and new arrays. The type of the field or parameter determines that of a list. The host is the struct or function. The contents of all structs must be known before this.
            static ast_node parse_default_value(const std::vector<language_token> &tokens, const token_part &expression, const type_expression &type, host_type host_environment_type, void *host_environment, compile_context &context);
    };
} // shade

#endif //SHADE_CONSTANT_EXPRESSION_PARSER_HPP
