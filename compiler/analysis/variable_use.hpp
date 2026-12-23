//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_VARIABLE_USE_HPP
#define SHADE_VARIABLE_USE_HPP

namespace shade {
    struct ast_node;

    enum class variable_action {
        /// Also for a change to the value that a reference refers to, because that does not change the variable itself.
        read,
        /// The variable is read, and has no value of its own afterwards.
        moved,
        /// The variable itself gets a new value.
        assigned,
        /// The variable is new, with or without an initial value. In a loop, this happens in each pass.
        declared
    };

    /// Something that happens to a parameter, a variable, or a field of `this`. See /docs/compiler/code-analysis.md#uses-of-a-variable.
    struct variable_use {
        variable_action action;
        /// Its `variable` tells which variable it is, and is always known.
        const ast_node *node;
        /// Only for `moved`: whether the target of the same assignment also uses the variable, as in `n.value = take(<- n);`.
        bool is_used_in_target = false;
    };
} // shade

#endif //SHADE_VARIABLE_USE_HPP
