//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FLOAT_OPERATIONS_HPP
#define SHADE_FLOAT_OPERATIONS_HPP

#include "machine_register.hpp"

namespace shade {
    struct machine_state;

    /// Calculations with floating-point numbers. The operands and the result have the same type. See /docs/compiler/code-generation/machine-layer.md#floating-point.
    class float_operations {
        private:
            machine_state &p_state;

        public:
            explicit float_operations(machine_state &state);

            void add(machine_register result, machine_register left, machine_register right) const;
            void subtract(machine_register result, machine_register left, machine_register right) const;
            void multiply(machine_register result, machine_register left, machine_register right) const;
            void divide(machine_register result, machine_register left, machine_register right) const;
            /// Has the sign of the left operand. NaN if the right one is 0.
            void remainder(machine_register result, machine_register left, machine_register right) const;
            /// Also changes the sign of 0 and NaN.
            void negate(machine_register result, machine_register value) const;
    };
} // shade

#endif //SHADE_FLOAT_OPERATIONS_HPP
