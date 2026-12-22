//
// Created by Laurens Ruijtenberg on 22/12/2026.
//

#ifndef SHADE_LAMBDA_PARSER_HPP
#define SHADE_LAMBDA_PARSER_HPP

#include <cstddef>
#include <optional>
#include <vector>

#include <shared/utils/cstring.hpp>

#include "../../ast/ast_node.hpp"
#include "../../compile_context.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/function_definition.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/variable_definition.hpp"
#include "../scanning/parsed_ranges.hpp"

#include "host_type.hpp"
#include "token_utils.hpp"

namespace shade {
    /// Turns a lambda into a generated struct with one method, and a node that creates a value of it. See /docs/compiler/parser/lambdas.md.
    class lambda_parser {
        private:
            /// Adds the field for a captured variable, of which the value is the node in the surrounding code. Returns nullptr after logging an error.
            static variable_definition *add_field(function_definition &lambda, const cstring &name, const ast_node &value, capture_kind kind, size_t token_index, const language_token &token, compile_context &context);
            /// Adds the field for one part of a capture list. Returns false after logging an error.
            static bool parse_capture(const std::vector<language_token> &tokens, const token_part &part, function_definition &lambda, const code_host &surroundings, compile_context &context);
            static bool parse_capture_list(const std::vector<language_token> &tokens, const parsed_range &list_range, function_definition &lambda, const code_host &surroundings, compile_context &context);
            /// Parses the parameters and the return type into the function. Returns false after logging an error.
            static bool parse_signature(const std::vector<language_token> &tokens, const parsed_ranges &ranges, function_definition &lambda, const code_host &surroundings, compile_context &context);
            /// Adds the value of each captured variable to the node. All fields of the struct must be known.
            static void add_captured_values(ast_node &node, const std::vector<language_token> &tokens, type_definition &type, const code_host &surroundings, compile_context &context);

        public:
            /// Whether a lambda starts at the given token, if a value is expected there.
            static bool is_lambda(const std::vector<language_token> &tokens, size_t token_index, size_t last_token_index);

            /// The code around a lambda: the function that contains it, or a block of a module-level statement. Empty if the function is not the method of a lambda.
            static std::optional<code_host> get_surroundings(const function_definition &function);

            /// Parses the lambda that starts at the given token. Returns the first token after its body, or nothing after logging an error.
            static std::optional<size_t> parse(ast_node &node, const std::vector<language_token> &tokens, size_t from_token_index, size_t last_token_index, const code_host &surroundings, compile_context &context);

            /// Captures a variable of the surrounding code, that the body uses at the given token. Every lambda around this one captures it first. Returns the field, or nullptr after logging an error.
            static variable_definition *capture(function_definition &lambda, const cstring &name, const std::vector<language_token> &tokens, size_t token_index, compile_context &context);

            /// Does the same for `this`, unless it has been captured already.
            static variable_definition *capture_this(function_definition &lambda, const std::vector<language_token> &tokens, size_t token_index, compile_context &context);
    };
} // shade

#endif //SHADE_LAMBDA_PARSER_HPP
