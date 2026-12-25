//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CONTROL_OPERATIONS_HPP
#define SHADE_CONTROL_OPERATIONS_HPP

#include "machine_label.hpp"
#include "machine_register.hpp"

namespace shade {
    struct machine_state;

    /// Labels and jumps. See /docs/compiler/code-generation/machine-layer.md#control.
    class control_operations {
        private:
            machine_state &p_state;

        public:
            explicit control_operations(machine_state &state);

            [[nodiscard]] machine_label create_label() const;
            /// The label belongs to the next operation.
            void place_label(machine_label label) const;
            void jump(machine_label target) const;
            /// Jumps if an integer is not 0.
            void jump_if_true(machine_register condition, machine_label target) const;
            /// Jumps if an integer is 0.
            void jump_if_false(machine_register condition, machine_label target) const;
    };
} // shade

#endif //SHADE_CONTROL_OPERATIONS_HPP
