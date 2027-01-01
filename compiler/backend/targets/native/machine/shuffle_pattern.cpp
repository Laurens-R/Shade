//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "shuffle_pattern.hpp"

#include <algorithm>
#include <utility>

namespace shade {
    shuffle_kind shuffle_pattern::find_kind(const std::span<const uint8_t> positions) {
        const size_t count = positions.size();
        const auto is_each = [&](const auto &get_position) {
            for (size_t index = 0; index < count; index++) {
                if (positions[index] != get_position(index)) {
                    return false;
                }
            }

            return true;
        };

        if (is_each([](const size_t index) { return index; })) {
            return shuffle_kind::copy;
        }

        if (is_each([&](const size_t) { return positions[0]; })) {
            return shuffle_kind::one_element;
        }

        if (is_each([&](const size_t index) { return index / 2 + index % 2 * count; })) {
            return shuffle_kind::interleave_lower;
        }

        if (is_each([&](const size_t index) { return count / 2 + index / 2 + index % 2 * count; })) {
            return shuffle_kind::interleave_upper;
        }

        const bool uses_second = std::ranges::any_of(positions, [&](const uint8_t position) { return position >= count; });

        return uses_second ? shuffle_kind::two_values : shuffle_kind::one_value;
    }

    shuffle_pattern::shuffle_pattern(const simd_element element, const machine_register left, const machine_register right, const std::span<const uint8_t> given_positions) : p_element(element), first(left), second(right), positions(given_positions.begin(), given_positions.end()) {
        const size_t count = positions.size();

        if (left == right) {
            for (auto &position : positions) {
                position = static_cast<uint8_t>(position % count);
            }
        } else if (positions[0] >= count) {
            std::swap(first, second);

            for (auto &position : positions) {
                position = static_cast<uint8_t>((position + count) % (count * 2));
            }
        }

        kind = find_kind(positions);
    }

    std::vector<uint8_t> shuffle_pattern::get_positions(const size_t group_size) const {
        const size_t group_count = get_bit_count(p_element) / 8 / group_size;
        std::vector<uint8_t> result;
        result.reserve(positions.size() * group_count);

        for (const auto position : positions) {
            for (size_t group = 0; group < group_count; group++) {
                result.push_back(static_cast<uint8_t>(position * group_count + group));
            }
        }

        return result;
    }
} // shade
