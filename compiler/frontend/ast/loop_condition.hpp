//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_LOOP_CONDITION_HPP
#define SHADE_LOOP_CONDITION_HPP

namespace shade {
    struct ast_node;

    /// Whether this is the condition of a `while (true)`, so that only a `break` ends the loop. No other condition is evaluated for that, see /docs/language/functions.md#return-type.
    bool is_endless_condition(const ast_node &condition);
} // shade

#endif //SHADE_LOOP_CONDITION_HPP
