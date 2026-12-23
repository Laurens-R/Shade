//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CALL_LOWERING_HPP
#define SHADE_CALL_LOWERING_HPP

#include <shared/bytecode/instruction.hpp>

#include "lowering_context.hpp"

namespace shade {
    /// Calls. See /docs/compiler/code-generation/bytecode.md#calls.
    class call_lowering {
        public:
            static void lower(lowering_context &context, const instruction &instruction);
    };
} // shade

#endif //SHADE_CALL_LOWERING_HPP
