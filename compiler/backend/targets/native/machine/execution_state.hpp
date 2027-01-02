//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_EXECUTION_STATE_HPP
#define SHADE_EXECUTION_STATE_HPP

#include <cstdint>

namespace shade {
    /// The memory that C++ and the generated code share. The code contains the addresses of these fields.
    struct execution_state {
        /// The place that `leave` returns to: the stack pointer of the last `enter`.
        uint64_t stored_stack_pointer = 0;
        /// The lowest address of the stack that a function can start with.
        uint64_t stack_limit = 0;
        /// Why `leave` was called. 0 if it was not.
        uint64_t reason = 0;
        uint64_t detail = 0;
        /// The address to which the last check of a test returns. 0 until there was one. See /docs/runtime/testing.md#position-of-a-check.
        uint64_t call_address = 0;
    };
} // shade

#endif //SHADE_EXECUTION_STATE_HPP
