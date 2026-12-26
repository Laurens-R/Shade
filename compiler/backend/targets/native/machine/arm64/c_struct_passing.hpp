//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_C_STRUCT_PASSING_HPP
#define SHADE_C_STRUCT_PASSING_HPP

#include <cstdint>

#include "../c_call_signature.hpp"
#include "../machine_type.hpp"

namespace shade {
    /// How macOS on ARM64 passes and returns a struct. See /docs/compiler/code-generation/external-functions.md#structs-and-addresses.
    struct c_struct_passing {
        /// Whether C gets the address of the struct. For a result, that is where C stores it.
        bool is_address = false;
        /// The type of the registers. The last integer can be larger than the rest of the struct.
        machine_type part_type = machine_type::i64;
        /// 0 for an empty struct, which is not passed.
        uint32_t part_count = 0;

        [[nodiscard]] static c_struct_passing create(const c_call_struct &structure);
    };
} // shade

#endif //SHADE_C_STRUCT_PASSING_HPP
