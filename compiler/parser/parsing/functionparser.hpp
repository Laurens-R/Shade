//
// Created by Laurens Ruijtenberg on 18/09/2026.
//

#ifndef SHADE_FUNCTIONPARSER_HPP
#define SHADE_FUNCTIONPARSER_HPP

#include <vector>

#include <shared/utils/cstring.hpp>

#include "../../lexer/lexer.hpp"
#include "../../compilecontext.hpp"
#include "../../meta/function_definition.hpp"
#include "../scanning/parsedranges.hpp"
#include "../scanning/range_parser.hpp"
#include "token_utils.hpp"

namespace shade {
    class function_parser {
        private:
            static const char *get_arguments_key(function_kind kind);
            static const char *get_body_key(function_kind kind);
            static bool validate_function_name(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, function_definition &func);
            static bool parse_generic_parameters(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, function_definition &func);
            /// Divides the tokens between the parentheses into arguments.
            static std::vector<token_part> split_arguments(const std::vector<language_token> &tokens, const token_part &arguments);
            static bool parse_argument(const std::vector<language_token> &tokens, const token_part &argument_part, compile_context &context, function_definition &func);
            static bool parse_return_type(const std::vector<language_token> &tokens, const parsed_range &return_type_range, compile_context &context, function_definition &func);
        public:
            /// The key of the range with the name. For a constructor or destructor, that is its keyword.
            static const char *get_name_key(function_kind kind);

            /// Parses the name, arguments and return type. All types must be registered before this.
            static bool parse_signature(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, function_definition &func);

            /// Parses the body. The signatures of all functions must be parsed before this.
            static void parse_body(const std::vector<language_token> &tokens, const parsed_ranges &ranges, compile_context &context, function_definition &func);

            /// Parses the signature and the body.
            static bool parse(const std::vector<language_token> &tokens, const parsed_ranges & ranges, compile_context &context, function_definition & func);
    };
} // shade

#endif //SHADE_FUNCTIONPARSER_HPP
