//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_SELECT_LOWERING_HPP
#define SHADE_SELECT_LOWERING_HPP

#include <shared/bytecode/instruction.hpp>

#include "lowering_context.hpp"

namespace shade {
    /// A `select`, and the comparison that it is joined with. See /docs/compiler/code-generation/bytecode.md#choosing-a-value.
    class select_lowering {
        public:
            static void lower(lowering_context &context, const instruction &instruction);
    };
} // shade

#endif //SHADE_SELECT_LOWERING_HPP
