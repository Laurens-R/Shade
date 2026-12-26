//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_REPETITION_REMOVER_HPP
#define SHADE_REPETITION_REMOVER_HPP

#include <shared/bytecode/bytecode_function.hpp>

namespace shade {
    /// Goes through a function once, and asks the class for each kind of instruction whether it is needed. One removed `load` can therefore make the calculations after it equal. See /docs/compiler/optimizer.md#4-equal-calculations-and-checks.
    class repetition_remover {
        public:
            static void run(bytecode_function &function);
    };
} // shade

#endif //SHADE_REPETITION_REMOVER_HPP
