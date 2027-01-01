//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_DATA_HPP
#define SHADE_SIMD_DATA_HPP

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "bytecode_number.hpp"
#include "bytecode_type.hpp"

namespace shade {
    /// The constants and the positions of the SIMD instructions of a program. See /docs/compiler/code-generation/simd.md#simd-data.
    struct simd_data {
        /// The bytes of a `simd_constant`, or the positions of a `simd_shuffle`.
        std::vector<std::vector<uint8_t>> rows{};

        /// Writes a number in a row, with its lowest byte first. Bits that do not fit in the element are left out.
        static void write_element(std::span<uint8_t> row, bytecode_type element, size_t index, uint64_t bits);

        /// The row for a value of this SIMD type with the same number for every element.
        static std::vector<uint8_t> create_repeated_row(bytecode_type type, uint64_t bits);

        /// Returns the number of an equal row if there is one already.
        simd_data_number add(std::span<const uint8_t> row);
        [[nodiscard]] const std::vector<uint8_t> &get(simd_data_number number) const;

        bool operator==(const simd_data &) const = default;
    };
} // shade

#endif //SHADE_SIMD_DATA_HPP
