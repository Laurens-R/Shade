//
// Created by Laurens Ruijtenberg on 18/09/2026.
//

#ifndef SHADE_FUNCTIONPARSER_HPP
#define SHADE_FUNCTIONPARSER_HPP

#include <optional>
#include <string_view>
#include <vector>

#include "../../compile_context.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/function_definition.hpp"
#include "../../meta/function_kind.hpp"
#include "../scanning/parsed_ranges.hpp"

#include "host_type.hpp"
#include "token_utils.hpp"

namespace shade {
    class function_parser {
        private:
            static std::string_view get_arguments_key(function_kind kind);
            static std::string_view get_body_key(function_kind kind);
            static bool validate_function_name(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, function_definition &func);
            static bool parse_generic_parameters(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, function_definition &func);
            /// Whether the last of the parts between the parentheses is a `...` that is allowed there. `parse_argument` reports every other one.
            static bool has_variable_arguments(const std::vector<language_token> &tokens, const std::vector<token_part> &parts, const function_definition &func);
            /// Checks whether an external function can have this type for a parameter or its return value. Returns false after logging an error.
            static bool check_external_type(const std::vector<language_token> &tokens, const type_expression &type, bool is_return_type, const function_definition &func, compile_context &context);
        public:
            /// Divides the tokens between the parentheses into arguments.
            static std::vector<token_part> split_arguments(const std::vector<language_token> &tokens, const token_part &arguments);

            /// Adds the argument, also if it has an error, so that the others keep their position. The host is only needed for a function in a body. Returns false after logging an error.
            static bool parse_argument(const std::vector<language_token> &tokens, const token_part &argument_part, compile_context &context, function_definition &func, const std::optional<code_host> &host = std::nullopt);

            /// Parses the type between the `->` and the `{`, which is the last token of the range. The host is only needed for a function in a body. Returns false after logging an error.
            static bool parse_return_type(const std::vector<language_token> &tokens, const parsed_range &return_type_range, compile_context &context, function_definition &func, const std::optional<code_host> &host = std::nullopt);

            /// Checks that every platform can pass the values of a function of C. Returns false after logging an error.
            static bool check_c_value_count(const std::vector<language_token> &tokens, compile_context &context, const function_definition &func);

            /// Checks that `main` in the global module has nothing that the start of the program cannot give it. Returns false after logging an error.
            static bool check_main(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, const function_definition &func);

            /// The key of the range with the name. For a constructor or destructor, that is its keyword.
            static std::string_view get_name_key(function_kind kind);

            /// Parses the name, arguments and return type, and stores whether they are valid in `is_signature_valid`. All types must be registered before this.
            /// Returns false if the body cannot be parsed, because the name or the generic parameters are invalid.
            static bool parse_signature(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, function_definition &func);

            /// Parses the default values of the parameters that contain a list. The fields and methods of all structs and instances must be known before this. Returns false after logging an error; the signature is then not valid.
            static bool parse_default_lists(const std::vector<language_token> &tokens, compile_context &context, function_definition &func);

            /// Parses the body. The signatures of all functions must be parsed before this.
            static void parse_body(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, function_definition &func);

            /// Parses the signature, the default values and the body. Returns whether the signature is valid.
            static bool parse(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, function_definition &func);
    };
} // shade

#endif //SHADE_FUNCTIONPARSER_HPP
