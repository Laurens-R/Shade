//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_SIMPLIFIER_HPP
#define SHADE_SIMD_SIMPLIFIER_HPP

#include <shared/bytecode/instruction.hpp>

#include "value_context.hpp"

namespace shade {
    /// Simplifies a `simd_splat` of a constant, and a `simd_reinterpret` of another one. See /docs/compiler/code-generation/simd.md#optimizer.
    class simd_simplifier {
        private:
            static bool simplify_reinterpret(value_context &context, instruction &instruction);

        public:
            /// Gives whether something has changed. The instruction must be a `simd_splat` or `simd_reinterpret`.
            static bool simplify(value_context &context, instruction &instruction);
    };
} // shade

#endif //SHADE_SIMD_SIMPLIFIER_HPP
