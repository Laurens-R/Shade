//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_CALCULATION_REUSER_HPP
#define SHADE_CALCULATION_REUSER_HPP

#include <optional>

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

        public:
            /// Both must exist as long as this object.
            calculation_reuser(const bytecode_function &function, equal_instructions &equal_instructions);

            /// The instruction must be in the block with this number.
            std::optional<register_number> find_result(block_number block, const instruction &instruction);
    };
} // shade

#endif //SHADE_CALCULATION_REUSER_HPP
