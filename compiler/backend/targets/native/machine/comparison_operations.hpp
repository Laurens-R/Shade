//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_COMPARISON_OPERATIONS_HPP
#define SHADE_COMPARISON_OPERATIONS_HPP

#include "comparison_kind.hpp"
#include "machine_constant.hpp"
#include "machine_label.hpp"
#include "machine_register.hpp"
#include "value_selection.hpp"

namespace shade {
    struct machine_state;

    /// Comparisons of two values of the same type. See /docs/compiler/code-generation/machine-layer.md#comparisons.
    class comparison_operations {
        private:
            machine_state &p_state;

        public:
            explicit comparison_operations(machine_state &state);

            /// Gives an `i8` that is 0 or 1.
            void compare(integer_comparison kind, machine_register result, machine_register left, machine_register right) const;
            void compare(integer_comparison kind, machine_register result, machine_register left, machine_constant right) const;
            void compare(float_comparison kind, machine_register result, machine_register left, machine_register right) const;
            /// Jumps if the comparison is true.
            void jump_if(integer_comparison kind, machine_register left, machine_register right, machine_label target) const;
            void jump_if(integer_comparison kind, machine_register left, machine_constant right, machine_label target) const;
            void jump_if(float_comparison kind, machine_register left, machine_register right, machine_label target) const;
            /// Chooses a value without a jump. The condition is an `i8` that is 0 or 1.
            void select(machine_register condition, const value_selection &values) const;
            /// Chooses the first value if the comparison is true. The compared values can have another type than the chosen ones.
            void select_if(integer_comparison kind, machine_register left, machine_register right, const value_selection &values) const;
            void select_if(integer_comparison kind, machine_register left, machine_constant right, const value_selection &values) const;
            void select_if(float_comparison kind, machine_register left, machine_register right, const value_selection &values) const;
    };
} // shade

#endif //SHADE_COMPARISON_OPERATIONS_HPP
