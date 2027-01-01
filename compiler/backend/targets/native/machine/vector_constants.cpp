//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "vector_constants.hpp"

namespace shade {
    uint64_t vector_constants::get_address(const std::span<const uint8_t> bytes) {
        aligned_bytes value;

        //a value of 16 bytes is stored twice, so that a value of 32 bytes with two equal halves can share its memory
        for (size_t index = 0; index < p_largest_size; index++) {
            value.bytes[index] = bytes[index % bytes.size()];
        }

        return reinterpret_cast<uint64_t>(p_values.insert(value).first->bytes.data());
    }
} // shade
