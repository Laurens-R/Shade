//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_SLOT_REMOVER_HPP
#define SHADE_SLOT_REMOVER_HPP

#include <cstddef>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_program.hpp>

namespace shade {
    /// Puts the parts of the slots that nothing else can reach in registers. See /docs/compiler/optimizer.md#2-variables-in-registers.
    class slot_remover {
        public:
            /// The room is the number of instructions and operands that the function can still get. If that is not enough, the function stays as it is.
            static void run(bytecode_program &program, bytecode_function &function, size_t room);
    };
} // shade

#endif //SHADE_SLOT_REMOVER_HPP
