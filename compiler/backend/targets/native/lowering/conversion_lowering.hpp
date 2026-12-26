//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CONVERSION_LOWERING_HPP
#define SHADE_CONVERSION_LOWERING_HPP

#include <shared/bytecode/instruction.hpp>

#include "lowering_context.hpp"

namespace shade {
    /// Conversions between types. See /docs/compiler/code-generation/bytecode.md#conversions.
    class conversion_lowering {
        public:
            static void lower(lowering_context &context, const instruction &instruction);
    };
} // shade

#endif //SHADE_CONVERSION_LOWERING_HPP
