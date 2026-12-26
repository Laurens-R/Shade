//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_STACK_CHECK_HPP
#define SHADE_STACK_CHECK_HPP

#include <cstdint>

namespace shade {
    /// The check of the stack in front of a function. See /docs/compiler/code-generation/machine-layer.md#check-of-the-stack.
    struct stack_check {
        /// The reason that `leave` gets if there is no room. The detail is the address of the code after the call.
        uint64_t reason = 0;
        /// How much room the function needs, in bytes.
        uint32_t size = 0;
        /// For a function that needs more than any stack has.
        bool always_fails = false;
    };
} // shade

#endif //SHADE_STACK_CHECK_HPP
