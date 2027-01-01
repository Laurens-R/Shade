//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_TO_INTEGER_HPP
#define SHADE_SIMD_TO_INTEGER_HPP

#include "../machine_register.hpp"

namespace shade {
    struct machine_state;

    /// Converts elements from `f32` to `i32`: to the nearest integer, or the nearest limit if it does not fit, and 0 for NaN. The instruction of AVX2 gives the smallest integer for both.
    class simd_to_integer {
        private:
            machine_state &p_state;

        public:
            explicit simd_to_integer(machine_state &state);

            void convert_to_signed(machine_register result, machine_register value) const;
            void convert_to_unsigned(machine_register result, machine_register value) const;
    };
} // shade

#endif //SHADE_SIMD_TO_INTEGER_HPP
