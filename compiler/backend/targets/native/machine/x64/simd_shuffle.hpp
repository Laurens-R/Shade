//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_X64_SIMD_SHUFFLE_HPP
#define SHADE_X64_SIMD_SHUFFLE_HPP

#include "../machine_register.hpp"
#include "../shuffle_pattern.hpp"
#include "../simd_element.hpp"

namespace shade {
    struct machine_state;

    /// Places elements at other positions. See /docs/compiler/code-generation/simd.md#shuffling.
    class simd_shuffle {
        private:
            machine_state &p_state;

            void interleave(simd_element element, machine_register result, const shuffle_pattern &pattern) const;
            /// For elements of at least 32 bits in one value.
            void move_elements(machine_register result, const shuffle_pattern &pattern) const;
            /// For any positions.
            void move_bytes(machine_register result, const shuffle_pattern &pattern) const;

        public:
            explicit simd_shuffle(machine_state &state);

            void shuffle(simd_element element, machine_register result, const shuffle_pattern &pattern) const;
    };
} // shade

#endif //SHADE_X64_SIMD_SHUFFLE_HPP
