//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_POWER_OF_TWO_SIMPLIFIER_HPP
#define SHADE_POWER_OF_TWO_SIMPLIFIER_HPP

#include <shared/bytecode/instruction.hpp>

#include "value_context.hpp"

namespace shade {
    /// Replaces a multiplication or an unsigned division by a power of two by a shift, and an unsigned remainder by `bitwise_and`. See /docs/compiler/optimizer.md#3-known-values-and-branches.
    class power_of_two_simplifier {
        public:
            /// Gives whether the instruction has changed. It does not if it is another one, or cannot be simplified.
            static bool simplify(value_context &context, instruction &instruction);
    };
} // shade

#endif //SHADE_POWER_OF_TWO_SIMPLIFIER_HPP
