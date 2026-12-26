//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "neutral_operand_remover.hpp"

#include <cstdint>
#include <limits>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/opcode.hpp>

namespace shade {
    namespace {
        /// Whether the calculation gives its first operand if the second one has this value.
        bool is_neutral(const opcode operation, const uint64_t value, const bytecode_type type) {
            const size_t bit_count = get_size(type) * 8;

            switch (operation) {
                case opcode::add:
                case opcode::subtract:
                case opcode::bitwise_or:
                case opcode::bitwise_xor:
                    return value == 0;
                case opcode::multiply:
                case opcode::divide_signed:
                case opcode::divide_unsigned:
                    return value == 1;
                case opcode::bitwise_and:
                    return value == std::numeric_limits<uint64_t>::max() >> (64 - bit_count);
                case opcode::shift_left:
                case opcode::shift_right_signed:
                case opcode::shift_right_unsigned:
                    //only the lowest bits count
                    return value % bit_count == 0;
                default:
                    return false;
            }
        }

        bool can_swap_operands(const opcode operation) {
            return operation == opcode::add || operation == opcode::multiply || operation == opcode::bitwise_and || operation == opcode::bitwise_or || operation == opcode::bitwise_xor;
        }
    }

    bool neutral_operand_remover::simplify(value_context &context, instruction &instruction) {
        const auto operands = context.get_operands(instruction);

        if (operands.size() != 2) {
            return false;
        }

        if (const auto right = context.find_constant(operands[1]); right && is_neutral(instruction.operation, *right, instruction.type)) {
            context.replace_result(instruction, operands[0]);
            return true;
        }

        if (!can_swap_operands(instruction.operation)) {
            return false;
        }

        if (const auto left = context.find_constant(operands[0]); left && is_neutral(instruction.operation, *left, instruction.type)) {
            context.replace_result(instruction, operands[1]);
            return true;
        }

        return false;
    }
} // shade
