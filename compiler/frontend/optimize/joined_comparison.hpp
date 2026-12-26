//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_JOINED_COMPARISON_HPP
#define SHADE_JOINED_COMPARISON_HPP

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/opcode.hpp>

namespace shade {
    /// Whether the instruction is a comparison that the backend can make one operation of with the `branch` or `select` directly after it. See /docs/compiler/code-generation/backend.md#blocks.
    inline bool can_be_joined(const bytecode_function &function, const instruction &comparison, const instruction &next_instruction) {
        const bool is_comparison = comparison.operation >= opcode::equal && comparison.operation < opcode::logical_not;
        const bool has_condition = next_instruction.operation == opcode::branch || next_instruction.operation == opcode::select;

        return is_comparison && has_condition && function.get_operands(next_instruction)[0] == comparison.result;
    }
} // shade

#endif //SHADE_JOINED_COMPARISON_HPP
