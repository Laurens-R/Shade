//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_REPEATED_CHECK_REMOVER_HPP
#define SHADE_REPEATED_CHECK_REMOVER_HPP

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/instruction.hpp>

#include "equal_instructions.hpp"

namespace shade {
    /// Finds the checks that have already been done with the same operands. The first one reports the error, so the position does not change. See /docs/compiler/optimizer.md#4-equal-calculations-and-checks.
    class repeated_check_remover {
        private:
            equal_instructions &p_equal_instructions;

        public:
            /// Must exist as long as this object.
            explicit repeated_check_remover(equal_instructions &equal_instructions);

            /// False for every other instruction.
            bool can_remove(const instruction &instruction, block_number block);
    };
} // shade

#endif //SHADE_REPEATED_CHECK_REMOVER_HPP
