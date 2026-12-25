//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_COMPARISON_LOWERING_HPP
#define SHADE_COMPARISON_LOWERING_HPP

#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/opcode.hpp>

#include "../machine/machine_label.hpp"
#include "lowering_context.hpp"

namespace shade {
    /// Comparisons. See /docs/compiler/code-generation/bytecode.md#comparisons.
    class comparison_lowering {
        public:
            static void lower(lowering_context &context, const instruction &instruction);

            /// Whether `jump_if` can lower the instruction.
            [[nodiscard]] static bool can_jump(opcode operation);
            /// Jumps if the comparison is true, without a register for the result.
            static void jump_if(lowering_context &context, const instruction &instruction, machine_label target);
    };
} // shade

#endif //SHADE_COMPARISON_LOWERING_HPP
