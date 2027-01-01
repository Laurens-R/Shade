//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_UNUSED_DATA_REMOVER_HPP
#define SHADE_UNUSED_DATA_REMOVER_HPP

#include <shared/bytecode/bytecode_program.hpp>

namespace shade {
    /// Removes the texts, variables of modules, signatures, rows of SIMD data and functions outside Shade that no instruction uses. A function with `@external_host` always stays. See /docs/compiler/optimizer.md#7-functions-without-a-use.
    class unused_data_remover {
        public:
            static void run(bytecode_program &program);
    };
} // shade

#endif //SHADE_UNUSED_DATA_REMOVER_HPP
