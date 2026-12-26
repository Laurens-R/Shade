//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "c_struct_passing.hpp"

#include <bit>

namespace shade {
    c_struct_passing get_struct_passing(const c_call_struct &structure) {
        constexpr uint32_t register_size = 8;

        if (structure.size == 0) {
            return c_struct_passing::not_passed;
        }

        return structure.size <= register_size && std::has_single_bit(structure.size) ? c_struct_passing::integer : c_struct_passing::address;
    }
} // shade
