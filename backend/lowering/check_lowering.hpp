//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CHECK_LOWERING_HPP
#define SHADE_CHECK_LOWERING_HPP

#include <shared/bytecode/instruction.hpp>

#include "lowering_context.hpp"

namespace shade {
    /// Checks that cause a runtime error if their condition does not hold. See /docs/compiler/code-generation/bytecode.md#checks.
    class check_lowering {
        public:
            static void lower(lowering_context &context, const instruction &instruction);
    };
} // shade

#endif //SHADE_CHECK_LOWERING_HPP
