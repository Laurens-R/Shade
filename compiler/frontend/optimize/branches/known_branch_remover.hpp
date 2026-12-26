//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_KNOWN_BRANCH_REMOVER_HPP
#define SHADE_KNOWN_BRANCH_REMOVER_HPP

#include <shared/bytecode/bytecode_function.hpp>

namespace shade {
    /// Replaces a `branch` by a `jump`, if its value is a constant or both of its targets are equal. See /docs/compiler/optimizer.md#3-known-values-and-branches.
    class known_branch_remover {
        public:
            static void run(bytecode_function &function);
    };
} // shade

#endif //SHADE_KNOWN_BRANCH_REMOVER_HPP
