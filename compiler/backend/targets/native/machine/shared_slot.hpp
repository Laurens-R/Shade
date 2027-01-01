//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_SHARED_SLOT_HPP
#define SHADE_SHARED_SLOT_HPP

#include <cstddef>
#include <cstdint>

namespace shade {
    /// What a place on the stack is used for that all calls of a function share, because only one call at a time needs it.
    enum class shared_slot : uint8_t {
        /// The arguments that a `call` or `call_address` passes in memory.
        memory_arguments,
        /// The arguments that a C function expects on the stack.
        c_arguments,
        /// The copies of structs and of single values for a call to a C function.
        c_copies,
        /// The SIMD values that a `call` or `call_address` passes by address.
        simd_arguments
    };

    inline constexpr size_t shared_slot_count = static_cast<size_t>(shared_slot::simd_arguments) + 1;
} // shade

#endif //SHADE_SHARED_SLOT_HPP
