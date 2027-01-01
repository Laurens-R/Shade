//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "simd_data.hpp"

#include <algorithm>
#include <cstddef>

#include "simd_shape.hpp"

namespace shade {
    void simd_data::write_element(const std::span<uint8_t> row, const bytecode_type element, const size_t index, uint64_t bits) {
        const size_t size = get_size(element);

        for (auto &byte : row.subspan(index * size, size)) {
            byte = static_cast<uint8_t>(bits);
            bits >>= 8;
        }
    }

    std::vector<uint8_t> simd_data::create_repeated_row(const bytecode_type type, const uint64_t bits) {
        const auto shape = get_simd_shape(type);
        std::vector<uint8_t> row(shape.size);

        for (size_t index = 0; index < shape.element_count; ++index) {
            write_element(row, shape.element, index, bits);
        }

        return row;
    }

    simd_data_number simd_data::add(const std::span<const uint8_t> row) {
        const auto existing = std::ranges::find_if(rows, [row](const std::vector<uint8_t> &other) { return std::ranges::equal(other, row); });
        const auto number = create_number<simd_data_number>(static_cast<size_t>(existing - rows.begin()));

        if (existing == rows.end()) {
            rows.emplace_back(row.begin(), row.end());
        }

        return number;
    }

    const std::vector<uint8_t> &simd_data::get(const simd_data_number number) const {
        return rows[get_index(number)];
    }
} // shade
