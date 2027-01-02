//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_COPY_DIVIDER_HPP
#define SHADE_COPY_DIVIDER_HPP

#include <cstddef>

#include <shared/bytecode/bytecode_function.hpp>

namespace shade {
    /// Replaces the copies of structs by a `load` and `store` for each part, so that `slot_remover` can put the structs in registers. See /docs/compiler/optimizer.md#copies-of-structs.
    class copy_divider {
        public:
            /// The room is the number of instructions and operands that the function can still get. If that is not enough, the function stays as it is.
            static void run(bytecode_function &function, size_t room);
    };
} // shade

#endif //SHADE_COPY_DIVIDER_HPP
