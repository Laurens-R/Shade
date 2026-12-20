//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_TYPED_DECLARATION_PARSER_HPP
#define SHADE_TYPED_DECLARATION_PARSER_HPP

#include <cstddef>
#include <memory>
#include <vector>

#include <shared/utils/cstring.hpp>

#include "../../ast/ast_node.hpp"
#include "../../compile_context.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/generic_scope.hpp"
#include "../../meta/type_expression.hpp"

#include "token_utils.hpp"

namespace shade {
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

            /// Checks the name after the type of a declaration, and that only a `=` can follow it. The part is the whole declaration. Also used for variables, of which the value is not a constant expression.
            static bool check_name(const std::vector<language_token> &tokens, const type_expression &type, const token_part &part, compile_context &context);

            /// Parses tokens that must be exactly one declaration. Everything that is correct is in the result, also if another part is wrong.
            static typed_declaration parse(const std::vector<language_token> &tokens, const token_part &part, compile_context &context, const cstring &module_path, const generic_scope &generics);
    };
} // shade

#endif //SHADE_TYPED_DECLARATION_PARSER_HPP
