//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "memory_parts.hpp"

#include <algorithm>
#include <bit>

namespace shade {
    memory_parts::memory_parts(const size_t size, const size_t largest_part) {
        if (size == 0) {
            return;
        }

        const size_t part_size = std::min(std::bit_floor(size), largest_part);
        size_t distance = 0;

        for (; distance + part_size <= size; distance += part_size) {
            p_parts[p_count++] = {.distance = distance, .size = part_size};
        }

        if (distance < size) {
            const size_t last_size = std::bit_ceil(size - distance);
            p_parts[p_count++] = {.distance = size - last_size, .size = last_size};
        }
    }

    bool memory_parts::is_possible(const size_t size) {
        return size <= limits::maximum_inline_copy_size;
    }

    memory_parts memory_parts::create_for_copy(const size_t size) {
        return {size, largest_copied_part};
    }

    memory_parts memory_parts::create_for_clear(const size_t size) {
        return {size, largest_cleared_part};
    }

    const memory_part *memory_parts::begin() const {
        return p_parts.data();
    }

    const memory_part *memory_parts::end() const {
        return p_parts.data() + p_count;
    }
} // shade
