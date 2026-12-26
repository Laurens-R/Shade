//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_UNUSED_CODE_REMOVER_HPP
#define SHADE_UNUSED_CODE_REMOVER_HPP

#include <shared/bytecode/bytecode_function.hpp>

namespace shade {
    /// Removes the instructions and block parameters that nothing needs. See /docs/compiler/optimizer.md#6-code-without-a-use.
    class unused_code_remover {
        public:
            static void run(bytecode_function &function);
    };
} // shade

#endif //SHADE_UNUSED_CODE_REMOVER_HPP
