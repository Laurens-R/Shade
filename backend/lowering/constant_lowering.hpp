//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CONSTANT_LOWERING_HPP
#define SHADE_CONSTANT_LOWERING_HPP

#include <shared/bytecode/instruction.hpp>

#include "lowering_context.hpp"

namespace shade {
    /// Constants and addresses. See /docs/compiler/code-generation/bytecode.md#constants-and-addresses.
    class constant_lowering {
        public:
            static void lower(lowering_context &context, const instruction &instruction);
    };
} // shade

#endif //SHADE_CONSTANT_LOWERING_HPP
