//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "loop_condition.hpp"

#include "../lang/spelling.hpp"
#include "../lexer/language_token.hpp"
#include "ast_node.hpp"

namespace shade {
    bool is_endless_condition(const ast_node &condition) {
        return condition.type == ast_node_types::constant_value && condition.token->has_spelling(spelling::literals::keyword_true);
    }
} // shade
