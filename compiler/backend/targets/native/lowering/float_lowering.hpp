//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FLOAT_LOWERING_HPP
#define SHADE_FLOAT_LOWERING_HPP

#include <shared/bytecode/instruction.hpp>

#include "lowering_context.hpp"

namespace shade {
    /// Calculations with floating-point numbers. See /docs/compiler/code-generation/bytecode.md#floating-point.
    class float_lowering {
        public:
            static void lower(lowering_context &context, const instruction &instruction);
    };
} // shade

#endif //SHADE_FLOAT_LOWERING_HPP
