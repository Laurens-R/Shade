//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_LOOP_SWAPPER_HPP
#define SHADE_LOOP_SWAPPER_HPP

#include <shared/bytecode/bytecode_function.hpp>

#include "counted_loops.hpp"
#include "loop_structure.hpp"

namespace shade {
    /// Swaps two loops inside each other, if the inner one then takes smaller steps in memory. See /docs/compiler/optimizer.md#swapped-loops.
    class loop_swapper {
        public:
            /// Whether two loops were swapped. The structure and the counted loops are then not correct anymore.
            static bool run(bytecode_function &function, const loop_structure &loops, const counted_loops &counted);
    };
} // shade

#endif //SHADE_LOOP_SWAPPER_HPP
