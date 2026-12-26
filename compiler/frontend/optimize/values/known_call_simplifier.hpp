//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_KNOWN_CALL_SIMPLIFIER_HPP
#define SHADE_KNOWN_CALL_SIMPLIFIER_HPP

#include <shared/bytecode/instruction.hpp>

#include "value_context.hpp"

namespace shade {
    /// Replaces a call of an address by a call of the function, if that is known. See /docs/compiler/optimizer.md#3-known-values-and-branches.
    class known_call_simplifier {
        public:
            /// Gives whether the instruction has changed. It does not if it is another one, or cannot be simplified.
            static bool simplify(value_context &context, instruction &instruction);
    };
} // shade

#endif //SHADE_KNOWN_CALL_SIMPLIFIER_HPP
