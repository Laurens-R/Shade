//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_UNUSED_SLOT_REMOVER_HPP
#define SHADE_UNUSED_SLOT_REMOVER_HPP

#include <shared/bytecode/bytecode_function.hpp>

namespace shade {
    /// Removes everything that is written to a slot that nothing reads. The slot itself is gone after `unused_code_remover`. See /docs/compiler/optimizer.md#6-code-without-a-use.
    class unused_slot_remover {
        public:
            static void run(bytecode_function &function);
    };
} // shade

#endif //SHADE_UNUSED_SLOT_REMOVER_HPP
