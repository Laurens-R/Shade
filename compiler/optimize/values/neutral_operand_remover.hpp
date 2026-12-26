//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_NEUTRAL_OPERAND_REMOVER_HPP
#define SHADE_NEUTRAL_OPERAND_REMOVER_HPP

#include <shared/bytecode/instruction.hpp>

#include "value_context.hpp"

namespace shade {
    /// Replaces an integer calculation that gives one of its own operands, such as `x + 0`, by that operand. See /docs/compiler/optimizer.md#3-known-values-and-branches.
    class neutral_operand_remover {
        public:
            /// Gives whether the instruction has changed. It does not if it is another one, or cannot be simplified.
            static bool simplify(value_context &context, instruction &instruction);
    };
} // shade

#endif //SHADE_NEUTRAL_OPERAND_REMOVER_HPP
