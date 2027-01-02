//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_CALCULATION_MOVER_HPP
#define SHADE_CALCULATION_MOVER_HPP

#include <shared/bytecode/bytecode_function.hpp>

#include "loop_structure.hpp"

namespace shade {
    /// Moves calculations that give the same result in each round to before the loop. See /docs/compiler/optimizer.md#calculations-before-the-loop.
    class calculation_mover {
        public:
            static void run(bytecode_function &function, loop_structure &loops);
    };
} // shade

#endif //SHADE_CALCULATION_MOVER_HPP
