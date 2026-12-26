//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "c_struct_operations.hpp"

#include <algorithm>
#include <bit>
#include <utility>

#include "function_operations.hpp"
#include "machine_state.hpp"
#include "machine_type.hpp"
#include "shared_slot.hpp"
#include "value_operations.hpp"

namespace shade {
    namespace {
        constexpr machine_type get_integer_type(const uint32_t size) {
            switch (size) {
                case 1:
                    return machine_type::i8;
                case 2:
                    return machine_type::i16;
                case 4:
                    return machine_type::i32;
                case 8:
                    return machine_type::i64;
                default:
                    std::unreachable();
            }
        }
    }

    c_struct_operations::c_struct_operations(machine_state &state) : p_state(state) {
    }

    void c_struct_operations::copy(const machine_register target, const uint32_t target_offset, const machine_register source, const uint32_t size) const {
        const value_operations values(p_state);

        for (uint32_t offset = 0; offset < size;) {
            const uint32_t copied = std::bit_floor(std::min(size - offset, part_size));
            const auto value = values.create_register(get_integer_type(copied));
            values.load(value, source, offset);
            values.store(target, target_offset + offset, value);
            offset += copied;
        }
    }

    machine_register c_struct_operations::load_part(const machine_register address, const uint32_t offset, const uint32_t size) const {
        const value_operations values(p_state);

        if (std::has_single_bit(size)) {
            const auto part = values.create_register(get_integer_type(size));
            values.load(part, address, offset);

            return part;
        }

        const auto first = values.create_register(machine_type::i64);
        const auto distance = values.create_register(machine_type::i64);
        values.constant(distance, offset);
        values.element_address(first, address, distance, 1);

        const auto complete = values.create_register(machine_type::i64);
        values.slot_address(complete, function_operations(p_state).get_shared_slot(shared_slot::c_copies, part_size, part_size));
        copy(complete, 0, first, size);

        const auto part = values.create_register(machine_type::i64);
        values.load(part, complete, 0);

        return part;
    }

    void c_struct_operations::store_part(const machine_register address, const uint32_t offset, const machine_register value, const uint32_t size) const {
        const value_operations values(p_state);

        if (size == part_size) {
            values.store(address, offset, value);
            return;
        }

        const auto complete = values.create_register(machine_type::i64);
        values.slot_address(complete, function_operations(p_state).get_shared_slot(shared_slot::c_copies, part_size, part_size));
        values.store(complete, 0, value);
        copy(address, offset, complete, size);
    }
} // shade
