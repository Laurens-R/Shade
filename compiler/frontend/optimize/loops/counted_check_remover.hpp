//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_COUNTED_CHECK_REMOVER_HPP
#define SHADE_COUNTED_CHECK_REMOVER_HPP

#include <shared/bytecode/bytecode_function.hpp>

#include "counted_loops.hpp"
#include "loop_structure.hpp"

namespace shade {
    /// Removes each `check_bounds` that can never fail, because the counter of a loop stays within the length. See /docs/compiler/optimizer.md#checks-of-an-index.
    class counted_check_remover {
        public:
            static void run(bytecode_function &function, const loop_structure &loops, const counted_loops &counted);
    };
} // shade

#endif //SHADE_COUNTED_CHECK_REMOVER_HPP
