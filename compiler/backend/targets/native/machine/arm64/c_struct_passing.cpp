//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "c_struct_passing.hpp"

namespace shade {
    namespace {
        constexpr uint32_t register_size = 8;
        constexpr uint32_t maximum_integer_count = 2;
        constexpr uint32_t maximum_float_count = 4;
    }

    c_struct_passing c_struct_passing::create(const c_call_struct &structure) {
        if (structure.floating_point_type) {
            const uint32_t count = structure.size / (get_bit_count(*structure.floating_point_type) / 8);

            if (count <= maximum_float_count) {
                return {.is_address = false, .part_type = *structure.floating_point_type, .part_count = count};
            }
        }

        if (structure.size > maximum_integer_count * register_size) {
            return {.is_address = true, .part_type = machine_type::i64, .part_count = 1};
        }

        return {.is_address = false, .part_type = machine_type::i64, .part_count = (structure.size + register_size - 1) / register_size};
    }
} // shade
