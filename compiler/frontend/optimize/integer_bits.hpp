//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_INTEGER_BITS_HPP
#define SHADE_INTEGER_BITS_HPP

#include <cstddef>
#include <cstdint>
#include <limits>

#include <shared/bytecode/bytecode_type.hpp>

namespace shade {
    constexpr size_t get_bit_count(const bytecode_type type) {
        return get_size(type) * 8;
    }

    /// Keeps the bits that belong to the type.
    constexpr uint64_t limit_to_type(const uint64_t value, const bytecode_type type) {
        return value & (std::numeric_limits<uint64_t>::max() >> (64 - get_bit_count(type)));
    }

    /// The fixed value of a `constant`, as a signed number.
    constexpr int64_t read_signed(const uint64_t value, const bytecode_type type) {
        const size_t unused_bit_count = 64 - get_bit_count(type);

        return static_cast<int64_t>(value << unused_bit_count) >> unused_bit_count;
    }

    constexpr int64_t get_largest_signed(const bytecode_type type) {
        return std::numeric_limits<int64_t>::max() >> (64 - get_bit_count(type));
    }

    constexpr int64_t get_smallest_signed(const bytecode_type type) {
        return std::numeric_limits<int64_t>::min() >> (64 - get_bit_count(type));
    }
} // shade

#endif //SHADE_INTEGER_BITS_HPP
