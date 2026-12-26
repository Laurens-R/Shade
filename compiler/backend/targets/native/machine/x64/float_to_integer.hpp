//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FLOAT_TO_INTEGER_HPP
#define SHADE_FLOAT_TO_INTEGER_HPP

#include <cstdint>

#include "../machine_register.hpp"

namespace shade {
    struct machine_state;

    /// Converts floating point to an integer. SSE2 can only convert to a signed integer, and gives the smallest one for NaN and for every number outside the range.
    class float_to_integer {
        private:
            machine_state &p_state;

            /// A new `f64` with a fixed value.
            [[nodiscard]] machine_register create_constant(double value) const;
            /// The value in a new `f64`, with 0 instead of NaN.
            [[nodiscard]] machine_register create_number(machine_register value) const;
            /// For an integer of at most 32 bits, because an `f64` contains all of its values.
            void convert_within_limits(machine_register result, machine_register value, int64_t minimum, int64_t maximum) const;
            void convert_to_signed_i64(machine_register result, machine_register value) const;
            void convert_to_unsigned_i64(machine_register result, machine_register value) const;

        public:
            explicit float_to_integer(machine_state &state);

            void convert_to_signed(machine_register result, machine_register value) const;
            void convert_to_unsigned(machine_register result, machine_register value) const;
    };
} // shade

#endif //SHADE_FLOAT_TO_INTEGER_HPP
