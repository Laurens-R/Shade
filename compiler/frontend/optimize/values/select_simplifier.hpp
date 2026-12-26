//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_SELECT_SIMPLIFIER_HPP
#define SHADE_SELECT_SIMPLIFIER_HPP

#include <shared/bytecode/instruction.hpp>

#include "value_context.hpp"

namespace shade {
    /// Replaces a `select` by one of its values, if it is known which one. See /docs/compiler/optimizer.md#3-known-values-and-branches.
    class select_simplifier {
        public:
            /// Gives whether the result has been replaced. The instruction must be a `select`.
            static bool simplify(value_context &context, const instruction &instruction);
    };
} // shade

#endif //SHADE_SELECT_SIMPLIFIER_HPP
