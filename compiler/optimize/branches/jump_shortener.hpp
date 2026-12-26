//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_JUMP_SHORTENER_HPP
#define SHADE_JUMP_SHORTENER_HPP

#include <cstddef>

#include <shared/bytecode/bytecode_function.hpp>

namespace shade {
    /// Skips a block that only does a `branch` on a value that it gets, for every target that gives it a constant. See /docs/compiler/optimizer.md#3-known-values-and-branches.
    class jump_shortener {
        public:
            /// The room is the number of instructions and operands that the function can still get.
            static void run(bytecode_function &function, size_t room);
    };
} // shade

#endif //SHADE_JUMP_SHORTENER_HPP
