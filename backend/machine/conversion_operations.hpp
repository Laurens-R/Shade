//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CONVERSION_OPERATIONS_HPP
#define SHADE_CONVERSION_OPERATIONS_HPP

#include "machine_register.hpp"

namespace shade {
    struct machine_state;

    /// Conversions between types. The types of the two registers determine what happens. See /docs/compiler/code-generation/machine-layer.md#conversions.
    class conversion_operations {
        private:
            machine_state &p_state;

        public:
            explicit conversion_operations(machine_state &state);

            /// To a larger integer.
            void extend_signed(machine_register result, machine_register value) const;
            void extend_unsigned(machine_register result, machine_register value) const;
            /// To a smaller integer.
            void truncate(machine_register result, machine_register value) const;
            /// Rounds to the nearest value, and to the even one if it is exactly halfway.
            void signed_to_float(machine_register result, machine_register value) const;
            void unsigned_to_float(machine_register result, machine_register value) const;
            /// Rounds as above. A number outside the range becomes the nearest limit, and NaN becomes 0.
            void float_to_signed(machine_register result, machine_register value) const;
            void float_to_unsigned(machine_register result, machine_register value) const;
            /// From an `f32` to an `f64`.
            void float_extend(machine_register result, machine_register value) const;
            /// From an `f64` to an `f32`.
            void float_truncate(machine_register result, machine_register value) const;
    };
} // shade

#endif //SHADE_CONVERSION_OPERATIONS_HPP
