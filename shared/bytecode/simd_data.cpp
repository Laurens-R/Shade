//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "simd_data.hpp"

#include <algorithm>
#include <cstddef>

namespace shade {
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
