//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_LOWERING_HPP
#define SHADE_SIMD_LOWERING_HPP

#include <shared/bytecode/instruction.hpp>

#include "lowering_context.hpp"

namespace shade {
    /// Everything for SIMD values. See /docs/compiler/code-generation/simd.md#backend.
    class simd_lowering {
        private:
            /// Making a value, and using its elements.
            static void lower_value(lowering_context &context, const instruction &instruction);
            static void lower_shift(lowering_context &context, const instruction &instruction);

        public:
            static void lower(lowering_context &context, const instruction &instruction);
    };
} // shade

#endif //SHADE_SIMD_LOWERING_HPP
