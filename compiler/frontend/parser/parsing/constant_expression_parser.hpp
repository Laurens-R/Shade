//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_CONSTANT_EXPRESSION_PARSER_HPP
#define SHADE_CONSTANT_EXPRESSION_PARSER_HPP

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <vector>

#include "../../ast/ast_node.hpp"
#include "../../compile_context.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/array_part.hpp"
#include "../../meta/type_error.hpp"
#include "../../meta/type_expression.hpp"
#include "../../meta/variable_definition.hpp"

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

            /// The first token after the name of an alias without a constructor, before the `(` of a conversion to it. Returns nothing for every other name.
            static std::optional<size_t> find_end_of_alias_name(const std::vector<language_token> &tokens, const token_part &expression, size_t name_index, const cstring &module_path, compile_context &context);

            /// The first token after a name that can be part of a constant through an enum or a conversion: the path of an enum value, or the name of an integer type, `char` or an enum before the `(` of a conversion. Returns nothing for every other name.
            /// Whether the path of an enum value has a name of that enum is only checked when the value is parsed.
            static std::optional<size_t> find_end_of_enum_name(const std::vector<language_token> &tokens, const token_part &expression, size_t name_index, const cstring &module_path, compile_context &context);

            /// The first name that cannot be used: every name except those in a `sizeof`, those that can be part of a constant through an enum, those of constants and other `const` variables, and those that a default value can have. The names are looked up from the host. If a token is given, a variable of a module must be declared before it. Does not log anything.
            static std::optional<size_t> find_unaccepted_name(const std::vector<language_token> &tokens, const token_part &expression, bool is_default_value, const code_host &host, std::optional<size_t> declared_before_token_index, compile_context &context);

            /// Checks that only names are used that `find_unaccepted_name` accepts. Returns false after logging an error.
            static bool check_names(const std::vector<language_token> &tokens, const token_part &expression, bool is_default_value, const code_host &host, compile_context &context);

        public:
            /// Checks whether a parsed default value is constant: it can only use a variable that is a constant, and cannot need a constructor. Returns false after logging an error.
            static bool check_value(const ast_node &value, compile_context &context);

            /// Parses the size of a fixed array, and calculates it if it does not depend on a generic parameter. The host determines where the names in a `sizeof` are looked up. Returns nothing after logging an error.
            static std::optional<array_part> parse_array_size(const std::vector<language_token> &tokens, const token_part &expression, const code_host &host, compile_context &context);

            /// Calculates the size of a fixed array that has been parsed. The first token is that of the size or the type, where an error is logged if the size is less than 1. Returns nothing after logging an error.
            static std::optional<uint64_t> calculate_array_size(const std::vector<language_token> &tokens, const ast_node &value, const language_token &first_token, compile_context &context);

            /// Calculates a constant expression that has been parsed in an integer type, as the bits of that type. Returns nothing after logging an error.
            static std::optional<uint64_t> calculate_bits(const std::vector<language_token> &tokens, const ast_node &value, primitive_types integer_type, compile_context &context);

            /// Calculates a constant expression that has been parsed as text, see `constant_evaluator::evaluate_text`. An error with the reason `depends_on_generic` has already been logged.
            static std::expected<std::optional<cstring>, type_error> calculate_text(const std::vector<language_token> &tokens, const ast_node &value, compile_context &context);

            /// Parses the type of a variable of a module that step 1 of pass 2 has registered. After an error, the type is unknown and `has_errors` is set.
            static void parse_constant_type(const std::vector<language_token> &tokens, variable_definition &variable, compile_context &context);

            /// Determines whether a variable of a module that step 1 of pass 2 has registered is a constant: parses its type, if that has not been done, and its initial value if that can be constant. Returns whether it is a constant, and false if its value is being determined. See /docs/compiler/parser/constants.md#constants-of-a-module.
            static bool complete_constant(const std::vector<language_token> &tokens, variable_definition &variable, compile_context &context);

            /// Parses the expression. The node has the state `compiler_error` if it is invalid or not constant; the error has then been logged.
            static ast_node parse(const std::vector<language_token> &tokens, const token_part &expression, const code_host &host, compile_context &context);

            /// Does the same for a default value that can contain lists and new arrays. The type of the field or parameter determines that of a list. The host is the struct or function. The contents of all structs must be known before this.
            static ast_node parse_default_value(const std::vector<language_token> &tokens, const token_part &expression, const type_expression &type, host_type host_environment_type, void *host_environment, compile_context &context);
    };
} // shade

#endif //SHADE_CONSTANT_EXPRESSION_PARSER_HPP
