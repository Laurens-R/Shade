//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_LOOP_CHECK_MOVER_HPP
#define SHADE_LOOP_CHECK_MOVER_HPP

#include <shared/bytecode/bytecode_function.hpp>

#include "counted_loops.hpp"
#include "loop_structure.hpp"

namespace shade {
    /// Moves the checks with which a loop always starts to before it, if they are the same in each round. See /docs/compiler/optimizer.md#checks-before-the-loop.
    class loop_check_mover {
        public:
            static void run(bytecode_function &function, loop_structure &loops, const counted_loops &counted);
    };
} // shade

#endif //SHADE_LOOP_CHECK_MOVER_HPP
