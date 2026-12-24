//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_C_STRUCT_PASSING_HPP
#define SHADE_C_STRUCT_PASSING_HPP

#include <cstdint>

#include "../c_call_signature.hpp"

namespace shade {
    /// How Windows on x64 passes and returns a struct. See /docs/compiler/code-generation/external-functions.md#structs-and-addresses.
    enum class c_struct_passing : uint8_t {
        /// An empty struct.
        not_passed,
        /// An integer with the size of the struct.
        integer,
        /// For a result, this is where C stores it.
        address
    };

    [[nodiscard]] c_struct_passing get_struct_passing(const c_call_struct &structure);
} // shade

#endif //SHADE_C_STRUCT_PASSING_HPP
