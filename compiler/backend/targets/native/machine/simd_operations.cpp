//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "simd_operations.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

#include "machine_state.hpp"
#include "machine_type.hpp"
#include "value_operations.hpp"

namespace shade {
    simd_operations::simd_operations(machine_state &state) : p_state(state) {
    }

    void simd_operations::constant(const machine_register result, const std::span<const uint8_t> bytes) const {
        if (std::ranges::all_of(bytes, [](const uint8_t byte) { return byte == 0; })) {
            clear_all_bits(result);
            return;
        }

        if (std::ranges::all_of(bytes, [](const uint8_t byte) { return byte == 0xFF; })) {
            set_all_bits(result);
            return;
        }

        const value_operations values(p_state);
        const auto address = values.create_register(machine_type::i64);
        values.constant(address, p_state.memory->constants.get_address(bytes));
        values.load(result, address, 0);
    }

    void simd_operations::splat(const simd_element element, const machine_register result, const machine_constant value) const {
        std::array<uint8_t, get_bit_count(machine_type::simd256) / 8> bytes{};
        const size_t element_size = get_bit_count(element) / 8;

        for (size_t index = 0; index < bytes.size(); index++) {
            bytes[index] = static_cast<uint8_t>(value.bits >> (index % element_size * 8));
        }

        constant(result, std::span(bytes).first(get_bit_count(result.type) / 8));
    }
} // shade
