//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_ROUND_JOINER_HPP
#define SHADE_ROUND_JOINER_HPP

#include <cstddef>

#include <shared/bytecode/bytecode_function.hpp>

#include "counted_loops.hpp"
#include "loop_structure.hpp"

namespace shade {
    /// Runs several rounds of a small loop with a single condition. See /docs/compiler/optimizer.md#rounds-together.
    class round_joiner {
        public:
            /// Whether there are any changes. The structure is then not correct anymore.
            static bool run(bytecode_function &function, const loop_structure &loops, const counted_loops &counted, size_t room);
    };
} // shade

#endif //SHADE_ROUND_JOINER_HPP
