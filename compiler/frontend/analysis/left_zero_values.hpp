//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_LEFT_ZERO_VALUES_HPP
#define SHADE_LEFT_ZERO_VALUES_HPP

#include <vector>

#include "value_use.hpp"

namespace shade {
    struct ast_node;
    struct function_definition;

    /// A variable, field or element that is moved, and gets the zero value of its type.
    struct left_zero_value {
        const ast_node *node;
        /// Whether that only happens if other code can still use the variable: for a local variable or parameter, a lambda that captures it by reference, and for a variable of a module in a module-level statement, a function.
        bool needs_other_use;
    };

    /// Finds the moves that leave a zero value behind. See /docs/language/types/references.md#moving.
    class left_zero_values {
        public:
            /// The parts of a value that are moved when it is used like this, in the order of the source. There are several for a `? :`. The function is nullptr in a module-level statement.
            static std::vector<left_zero_value> find(const value_use &use, const function_definition *function);

            /// The variable that a lambda captures by reference, if this use does that and the variable is not a reference itself. Otherwise nullptr.
            static const ast_node *find_captured_variable(const value_use &use);
    };
} // shade

#endif //SHADE_LEFT_ZERO_VALUES_HPP
