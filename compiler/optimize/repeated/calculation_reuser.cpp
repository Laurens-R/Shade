//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "calculation_reuser.hpp"

#include <shared/bytecode/instruction_effect.hpp>
#include <shared/bytecode/opcode.hpp>

#include "../instruction_effects.hpp"

namespace shade {
    calculation_reuser::calculation_reuser(const bytecode_function &function, equal_instructions &equal_instructions) : p_function(function), p_equal_instructions(equal_instructions) {
    }

    bool calculation_reuser::is_joined_with_branch(const bytecode_block &block, const instruction &instruction) const {
        if (instruction.operation < opcode::equal || instruction.operation >= opcode::logical_not) {
            return false;
        }

        //the instruction is never the last one of the block
        const auto &next_instruction = *(&instruction + 1);

        return &next_instruction == &block.instructions.back() && next_instruction.operation == opcode::branch && p_function.get_operands(next_instruction)[0] == instruction.result;
    }

    std::optional<register_number> calculation_reuser::find_result(const bytecode_block &block, const block_number number, const instruction &instruction) {
        if (get_effect(instruction) != instruction_effect::none || is_joined_with_branch(block, instruction)) {
            return std::nullopt;
        }

        return p_equal_instructions.find_or_add(instruction, number);
    }
} // shade
