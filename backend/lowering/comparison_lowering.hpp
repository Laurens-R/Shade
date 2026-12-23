//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_COMPARISON_LOWERING_HPP
#define SHADE_COMPARISON_LOWERING_HPP

#include <shared/bytecode/instruction.hpp>

#include "lowering_context.hpp"

namespace shade {
    /// Comparisons. See /docs/compiler/code-generation/bytecode.md#comparisons.
    class comparison_lowering {
        public:
            static void lower(lowering_context &context, const instruction &instruction);
    };
} // shade

#endif //SHADE_COMPARISON_LOWERING_HPP
