//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SHUFFLE_PATTERN_HPP
#define SHADE_SHUFFLE_PATTERN_HPP

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "machine_register.hpp"
#include "simd_element.hpp"

namespace shade {
    /// The special cases of a shuffle, in the order in which the first one that fits is used.
    enum class shuffle_kind : uint8_t {
        copy,
        /// The same element everywhere.
        one_element,
        /// The lower elements of both values in turn.
        interleave_lower,
        interleave_upper,
        /// Any other positions in the first value.
        one_value,
        two_values
    };

    /// What a shuffle does, without the differences that do not matter: the first element always comes from the first value. See /docs/compiler/code-generation/simd.md#shuffling.
    class shuffle_pattern {
        private:
            simd_element p_element;

            [[nodiscard]] static shuffle_kind find_kind(std::span<const uint8_t> positions);

        public:
            shuffle_kind kind = shuffle_kind::two_values;
            machine_register first;
            machine_register second;
            /// For each element of the result. The elements of the second value follow those of the first one.
            std::vector<uint8_t> positions;

            /// Both values can be the same register.
            shuffle_pattern(simd_element element, machine_register left, machine_register right, std::span<const uint8_t> given_positions);

            /// The same for each group of bytes, which is at most as large as an element.
            [[nodiscard]] std::vector<uint8_t> get_positions(size_t group_size) const;
    };
} // shade

#endif //SHADE_SHUFFLE_PATTERN_HPP
