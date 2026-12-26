//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_COMPARISON_LOWERING_HPP
#define SHADE_COMPARISON_LOWERING_HPP

#include <shared/bytecode/instruction.hpp>

#include "../machine/machine_label.hpp"
#include "../machine/value_selection.hpp"
#include "lowering_context.hpp"

namespace shade {
    /// Comparisons. See /docs/compiler/code-generation/bytecode.md#comparisons.
    class comparison_lowering {
        public:
            static void lower(lowering_context &context, const instruction &instruction);

            /// Whether the instruction is a comparison that becomes one operation with the `branch` or `select` directly after it, because nothing else uses its result.
            [[nodiscard]] static bool is_joined(const lowering_context &context, const instruction &instruction, const shade::instruction &next_instruction);
            /// Jumps if the comparison is true, without a register for the result.
            static void jump_if(lowering_context &context, const instruction &instruction, machine_label target);
            /// Chooses the first value if the comparison is true, without a register for the result.
            static void select_if(lowering_context &context, const instruction &instruction, const value_selection &values);
    };
} // shade

#endif //SHADE_COMPARISON_LOWERING_HPP
