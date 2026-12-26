//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_INTEGER_LOWERING_HPP
#define SHADE_INTEGER_LOWERING_HPP

#include <shared/bytecode/instruction.hpp>

#include "lowering_context.hpp"

namespace shade {
    /// Calculations with integers. See /docs/compiler/code-generation/bytecode.md#integers.
    class integer_lowering {
        public:
            static void lower(lowering_context &context, const instruction &instruction);
    };
} // shade

#endif //SHADE_INTEGER_LOWERING_HPP
