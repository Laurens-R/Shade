//
// Created by Laurens Ruijtenberg on 14/09/2026.
//

#ifndef SHADE_TYPEEXPRESSIONPARSER_HPP
#define SHADE_TYPEEXPRESSIONPARSER_HPP

#include <cstddef>
#include <expected>
#include <optional>
#include <string_view>
#include <vector>

#include <shared/utils/cstring.hpp>

#include "../../compile_context.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/generic_scope.hpp"
#include "../../meta/type_expression.hpp"
#include "../scanning/parsed_ranges.hpp"

#include "host_type.hpp"
#include "token_utils.hpp"

namespace shade {
    enum class type_expression_errors {
        core_type_not_in_expression,
        core_type_not_found_in_namespace
    };

    class type_expression_parser {
        private:
            /// The tokens of a type, and where its names are looked up.
            struct source_scope {
                const std::vector<language_token> &tokens;
                compile_context &context;
                const cstring &module_path;
                const generic_scope &generics;
                /// Empty outside a body.
                const std::optional<code_host> &host;
            };

            /// Logs an error, and marks the type as invalid.
            static void reject(type_expression &type, size_t token_index, std::string_view message, const source_scope &scope);
            static std::expected<type_expression, type_expression_errors> parse_named_type(size_t from_token_index, size_t to_token_index, const source_scope &scope);
            /// Parses the type of a function. Empty if the tokens do not start with one.
            static std::optional<type_expression> parse_function_type(size_t from_token_index, size_t to_token_index, const source_scope &scope);
            static void parse_generic_arguments(type_expression &type, const std::optional<parsed_range> &argument_range, const source_scope &scope);
            /// Logs an error if an array is too large for any program.
            static void validate_array_size(type_expression &type, size_t token_index, const source_scope &scope);
            /// Parses the brackets after the type of an element. If there are any, the type becomes that of the array.
            static void parse_array_parts(type_expression &type, size_t to_token_index, const source_scope &scope);
            /// Parses an array of which the type of the elements is between parentheses, such as `owned (ref node)[]`. Empty if the tokens do not start with one.
            static std::optional<type_expression> parse_grouped_type(size_t from_token_index, size_t to_token_index, const source_scope &scope);
            /// Parses all pairs of brackets, starting at the end of the type, and moves that end after them.
            static std::vector<array_part> parse_brackets(type_expression &type, size_t to_token_index, const source_scope &scope);
            static void set_array_type(type_expression &type, const std::vector<array_part> &parts, bool is_owned, bool is_const, size_t bracket_index, const source_scope &scope);
            /// Parses types that are separated by commas. The owner becomes invalid if one of them is.
            static std::vector<type_expression> parse_type_list(type_expression &owner, const token_part &list, const source_scope &scope);
            static std::optional<type_expression> parse_complete_type(const token_part &part, const source_scope &scope);
        public:
            /// Whether the token is `owned`, `const`, `ref` or `ptr`.
            static bool is_modifier(const language_token &token);

            static constexpr std::string_view array_too_large_message = "This array is too large.";
            static constexpr std::string_view empty_generic_list_message = "The list of generic arguments is empty. Leave out the brackets.";

            /// Parses the type at the start of the tokens, which can be followed by other tokens. An unknown type is not logged as an error.
            /// The host is the body that the type is written in. An array size can use its variables in a `sizeof`.
            static std::expected<type_expression, type_expression_errors> parse(const std::vector<language_token> &tokens, size_t from_token_index, size_t to_token_index, compile_context &context, const cstring &current_namespace, const generic_scope &generics = {}, const std::optional<code_host> &host = {});

            /// Parses tokens that must be exactly one type. Returns nothing if the type is invalid; the error has then been logged.
            static std::optional<type_expression> parse_complete(const std::vector<language_token> &tokens, const token_part &part, compile_context &context, const cstring &current_namespace, const generic_scope &generics = {}, const std::optional<code_host> &host = {});

            /// The first token after the type at the start of the tokens, or nothing if they cannot be a type. Does not look up names or log errors.
            static std::optional<size_t> find_end(const std::vector<language_token> &tokens, size_t from_token_index, size_t to_token_index);

            /// The first token after the generic arguments that start with the given `<` in an expression, or nothing if it is a comparison.
            /// Does not look up names or log errors. See /docs/language/lexical-structure.md#shift-operators-and-generics.
            static std::optional<size_t> find_generic_arguments_end(const std::vector<language_token> &tokens, size_t from_token_index, size_t to_token_index);

            /// Parses the types between `<` and `>`, separated by commas. Returns nothing if one of them is invalid; the error has then been logged.
            static std::optional<std::vector<type_expression>> parse_list(const std::vector<language_token> &tokens, const token_part &part, compile_context &context, const cstring &current_namespace, const generic_scope &generics = {}, const std::optional<code_host> &host = {});
    };
} // shade

#endif //SHADE_TYPEEXPRESSIONPARSER_HPP
