//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_CALCULATION_REUSER_HPP
#define SHADE_CALCULATION_REUSER_HPP

#include <optional>

#include <shared/bytecode/bytecode_block.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/instruction.hpp>

#include "equal_instructions.hpp"

namespace shade {
    /// Finds the result of an equal calculation, for an instruction that only gives a result. See /docs/compiler/optimizer.md#4-equal-calculations-and-checks.
    class calculation_reuser {
        private:
            const bytecode_function &p_function;
            equal_instructions &p_equal_instructions;

            /// Whether the backend makes one jump of the instruction and the `branch` after it. That is better than using an earlier result.
            [[nodiscard]] bool is_joined_with_branch(const bytecode_block &block, const instruction &instruction) const;

        public:
            /// Both must exist as long as this object.
            calculation_reuser(const bytecode_function &function, equal_instructions &equal_instructions);

            /// The instruction must be in the block.
            std::optional<register_number> find_result(const bytecode_block &block, block_number number, const instruction &instruction);
    };
} // shade

#endif //SHADE_CALCULATION_REUSER_HPP
