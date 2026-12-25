//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_INTEGER_OPERATIONS_HPP
#define SHADE_INTEGER_OPERATIONS_HPP

#include "machine_constant.hpp"
#include "machine_register.hpp"

namespace shade {
    struct machine_state;

    /// Calculations with integers. The operands and the result have the same type. See /docs/compiler/code-generation/machine-layer.md#integers.
    class integer_operations {
        private:
            machine_state &p_state;

        public:
            explicit integer_operations(machine_state &state);

            void add(machine_register result, machine_register left, machine_register right) const;
            void add(machine_register result, machine_register left, machine_constant right) const;
            void subtract(machine_register result, machine_register left, machine_register right) const;
            void subtract(machine_register result, machine_register left, machine_constant right) const;
            void multiply(machine_register result, machine_register left, machine_register right) const;
            void negate(machine_register result, machine_register value) const;
            /// The divisor must not be 0. The smallest number divided by -1 gives that same number.
            void divide_signed(machine_register result, machine_register left, machine_register right) const;
            void divide_unsigned(machine_register result, machine_register left, machine_register right) const;
            /// The divisor must not be 0. The smallest number divided by -1 gives 0.
            void remainder_signed(machine_register result, machine_register left, machine_register right) const;
            void remainder_unsigned(machine_register result, machine_register left, machine_register right) const;
            void bitwise_and(machine_register result, machine_register left, machine_register right) const;
            void bitwise_or(machine_register result, machine_register left, machine_register right) const;
            void bitwise_xor(machine_register result, machine_register left, machine_register right) const;
            void bitwise_not(machine_register result, machine_register value) const;
            /// Only the lowest 3, 4, 5 or 6 bits of the right operand count, depending on the type.
            void shift_left(machine_register result, machine_register left, machine_register right) const;
            void shift_right_signed(machine_register result, machine_register left, machine_register right) const;
            void shift_right_unsigned(machine_register result, machine_register left, machine_register right) const;
    };
} // shade

#endif //SHADE_INTEGER_OPERATIONS_HPP
