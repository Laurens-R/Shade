//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_BLOCK_JOINER_HPP
#define SHADE_BLOCK_JOINER_HPP

#include <shared/bytecode/bytecode_function.hpp>

namespace shade {
    /// Makes one block of two, if the first one ends with the only jump to the second one. See /docs/compiler/optimizer.md#3-known-values-and-branches.
    class block_joiner {
        public:
            static void run(bytecode_function &function);
    };
} // shade

#endif //SHADE_BLOCK_JOINER_HPP
