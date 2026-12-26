//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_CONSTANT_CALCULATOR_HPP
#define SHADE_CONSTANT_CALCULATOR_HPP

#include <cstdint>
#include <optional>
#include <span>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instruction.hpp>

#include "value_context.hpp"

namespace shade {
    /// Does a calculation, comparison or conversion of which all operands are constants. See /docs/compiler/optimizer.md#3-known-values-and-branches.
    class constant_calculator {
        public:
            /// The bits of the result, exactly as the machine code would give them. Empty if the instruction is not a calculation, if it divides an integer by 0, or if the result is NaN. All operands have the same type.
            [[nodiscard]] static std::optional<uint64_t> calculate(const instruction &instruction, std::span<const uint64_t> operands, bytecode_type operand_type);

            /// Gives whether the instruction has changed. It does not if it is another one, or cannot be calculated.
            static bool simplify(value_context &context, instruction &instruction);
    };
} // shade

#endif //SHADE_CONSTANT_CALCULATOR_HPP
