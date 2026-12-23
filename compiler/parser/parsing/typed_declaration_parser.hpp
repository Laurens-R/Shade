//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_TYPED_DECLARATION_PARSER_HPP
#define SHADE_TYPED_DECLARATION_PARSER_HPP

#include <cstddef>
#include <memory>
#include <optional>
#include <vector>

#include <shared/utils/cstring.hpp>

#include "../../ast/ast_node.hpp"
#include "../../compile_context.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/generic_scope.hpp"
#include "../../meta/type_expression.hpp"

#include "host_type.hpp"
#include "token_utils.hpp"

namespace shade {
    enum class declaration_kinds {
        /// Also a variable of a module.
        variable,
        field,
        parameter
    };

    /// Parses a type, a name and an optional default value: a parameter of a function or a field of a struct. The check of the name is the same for a variable.
    class typed_declaration_parser {
        public:
            struct typed_declaration {
                /// Unknown if the type is wrong.
                type_expression type;
                /// Empty if there is no valid name.
                cstring name = cstring::empty();
                size_t name_token_index = 0;
                /// Empty if there is no default value, and an invalid node if it is wrong.
                std::shared_ptr<ast_node> default_value;
                /// False if an error has been logged for any part.
                bool is_valid = false;
            };

            /// Checks the name after the type of a declaration, and that only an operator that gives it a value can follow. The part is the whole declaration. Also used for variables, of which the value is not a constant expression.
            static bool check_name(const std::vector<language_token> &tokens, const type_expression &type, const token_part &part, declaration_kinds kind, compile_context &context);

            /// Checks whether the operator after the name fits the type and the default value, if there is one. Also needed for an instance. Returns false after logging an error.
            static bool check_default_value(const std::vector<language_token> &tokens, const type_expression &type, const std::shared_ptr<ast_node> &default_value, bool is_parameter, compile_context &context);

            /// Parses the default value of a field or parameter again if it contains a list or a new array, because those need the contents of other structs. The host is the struct or function, and the end is the first token after the declaration.
            /// Returns nothing if there is no such default value, or if it already has an error. The result is an invalid node after logging an error.
            static std::optional<ast_node> parse_default_list(const std::vector<language_token> &tokens, const type_expression &type, const std::shared_ptr<ast_node> &default_value, size_t declaration_end_token_index, host_type host_environment_type, void *host_environment, compile_context &context);

            /// Parses tokens that must be exactly one declaration. Everything that is correct is in the result, also if another part is wrong. A default value with a list or a new array is an empty node until `parse_default_list` is used.
            /// The host is only needed inside a body, so that the size of an array can use a local constant.
            static typed_declaration parse(const std::vector<language_token> &tokens, const token_part &part, declaration_kinds kind, compile_context &context, const cstring &module_path, const generic_scope &generics, const std::optional<code_host> &host = std::nullopt);
    };
} // shade

#endif //SHADE_TYPED_DECLARATION_PARSER_HPP
