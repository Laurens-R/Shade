//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_SELECT_MAKER_HPP
#define SHADE_SELECT_MAKER_HPP

#include <cstddef>

#include <shared/bytecode/bytecode_function.hpp>

namespace shade {
    /// Replaces a `branch` that only chooses between values by a `select` for each of them. See /docs/compiler/optimizer.md#values-chosen-without-a-branch.
    class select_maker {
        public:
            /// The room is the number of instructions and operands that the function can still get. The blocks in between stay, without a path to them.
            static void run(bytecode_function &function, size_t room);
    };
} // shade

#endif //SHADE_SELECT_MAKER_HPP
