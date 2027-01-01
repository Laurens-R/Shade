//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_ARM64_SIMD_SHUFFLE_HPP
#define SHADE_ARM64_SIMD_SHUFFLE_HPP

#include <cstdint>
#include <span>

#include "../machine_register.hpp"
#include "../shuffle_pattern.hpp"
#include "../simd_element.hpp"

namespace shade {
    struct machine_state;

    /// Places elements at other positions. See /docs/compiler/code-generation/simd.md#shuffling.
    class simd_shuffle {
        private:
            machine_state &p_state;

            void copy_element(simd_element element, machine_register result, const shuffle_pattern &pattern) const;
            /// Makes a register of any 16 bytes in the two values.
            [[nodiscard]] machine_register collect_bytes(const shuffle_pattern &pattern, std::span<const uint8_t> positions) const;

        public:
            explicit simd_shuffle(machine_state &state);

            void shuffle(simd_element element, machine_register result, const shuffle_pattern &pattern) const;
    };
} // shade

#endif //SHADE_ARM64_SIMD_SHUFFLE_HPP
