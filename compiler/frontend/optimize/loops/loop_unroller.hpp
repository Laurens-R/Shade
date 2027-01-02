//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_LOOP_UNROLLER_HPP
#define SHADE_LOOP_UNROLLER_HPP

#include <cstddef>

#include <shared/bytecode/bytecode_function.hpp>

#include "counted_loops.hpp"
#include "loop_structure.hpp"

namespace shade {
    /// Replaces a loop with few rounds by its rounds. See /docs/compiler/optimizer.md#loops-with-few-rounds.
    class loop_unroller {
        public:
            /// Whether a loop was replaced. The structure is then not correct anymore.
            static bool run(bytecode_function &function, const loop_structure &loops, const counted_loops &counted, size_t room);
    };
} // shade

#endif //SHADE_LOOP_UNROLLER_HPP
