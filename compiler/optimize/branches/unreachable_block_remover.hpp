//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_UNREACHABLE_BLOCK_REMOVER_HPP
#define SHADE_UNREACHABLE_BLOCK_REMOVER_HPP

#include <shared/bytecode/bytecode_function.hpp>

namespace shade {
    /// Removes the blocks without a path to them. See /docs/compiler/optimizer.md#3-known-values-and-branches.
    class unreachable_block_remover {
        public:
            static void run(bytecode_function &function);
    };
} // shade

#endif //SHADE_UNREACHABLE_BLOCK_REMOVER_HPP
