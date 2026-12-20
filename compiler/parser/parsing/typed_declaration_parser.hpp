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

#include "token_utils.hpp"

namespace shade {
    /// Parses a type, a name and an optional default value: a parameter of a function or a field of a struct.
    class typed_declaration_parser {
        public:
            struct typed_declaration {
                type_expression type;
                cstring name;
                size_t name_token_index;
                /// Empty if there is no default value.
                std::shared_ptr<ast_node> default_value;
            };

            /// Parses tokens that must be exactly one declaration. Returns nothing if it is invalid; the error has then been logged.
            static std::optional<typed_declaration> parse(const std::vector<language_token> &tokens, const token_part &part, compile_context &context, const cstring &module_path, const generic_scope &generics);
    };
} // shade

#endif //SHADE_TYPED_DECLARATION_PARSER_HPP
