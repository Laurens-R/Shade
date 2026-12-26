//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_ADDRESS_SIMPLIFIER_HPP
#define SHADE_ADDRESS_SIMPLIFIER_HPP

#include <shared/bytecode/instruction.hpp>

#include "value_context.hpp"

namespace shade {
    /// Makes one `offset_address` out of several, and out of an `element_address` with a constant index. See /docs/compiler/optimizer.md#3-known-values-and-branches.
    class address_simplifier {
        public:
            /// Gives whether the instruction has changed. It does not if it is another one, or cannot be simplified.
            static bool simplify(value_context &context, instruction &instruction);
    };
} // shade

#endif //SHADE_ADDRESS_SIMPLIFIER_HPP
