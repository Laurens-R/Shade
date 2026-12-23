//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_MEMORY_LOWERING_HPP
#define SHADE_MEMORY_LOWERING_HPP

#include <shared/bytecode/instruction.hpp>

#include "lowering_context.hpp"

namespace shade {
    /// Loads, stores, and copies of memory. See /docs/compiler/code-generation/bytecode.md#memory.
    class memory_lowering {
        public:
            static void lower(lowering_context &context, const instruction &instruction);
    };
} // shade

#endif //SHADE_MEMORY_LOWERING_HPP
