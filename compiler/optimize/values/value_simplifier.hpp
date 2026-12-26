//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_VALUE_SIMPLIFIER_HPP
#define SHADE_VALUE_SIMPLIFIER_HPP

#include <cstddef>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_program.hpp>

namespace shade {
    /// Goes through a function once, and lets the class for each instruction simplify it. See /docs/compiler/optimizer.md#3-known-values-and-branches.
    class value_simplifier {
        public:
            /// The room is the number of instructions and operands that the function can still get.
            static void run(const bytecode_program &program, bytecode_function &function, size_t room);
    };
} // shade

#endif //SHADE_VALUE_SIMPLIFIER_HPP
