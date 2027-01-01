//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_TO_FLOAT_HPP
#define SHADE_SIMD_TO_FLOAT_HPP

#include "../machine_register.hpp"

namespace shade {
    struct machine_state;

    /// Converts elements from `i32` to `f32`. AVX2 can only convert signed integers.
    class simd_to_float {
        private:
            machine_state &p_state;

        public:
            explicit simd_to_float(machine_state &state);

            void convert_unsigned(machine_register result, machine_register value) const;
    };
} // shade

#endif //SHADE_SIMD_TO_FLOAT_HPP
