//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "integer_lowering.hpp"

#include <shared/bytecode/opcode.hpp>

#include "../../../backend_exception.hpp"

namespace shade {
    void integer_lowering::lower(lowering_context &context, const instruction &instruction) {
        const auto &integers = context.code.integers;
        const auto result = context.get_result(instruction);
        const auto left = context.get_operand(instruction, 0);

        //these have one operand
        if (instruction.operation == opcode::negate) {
            integers.negate(result, left);
            return;
        }

        if (instruction.operation == opcode::bitwise_not) {
            integers.bitwise_not(result, left);
            return;
        }

        if (const auto constant = context.find_constant(instruction, 1)) {
            if (instruction.operation == opcode::add) {
                integers.add(result, left, *constant);
                return;
            }

            if (instruction.operation == opcode::subtract) {
                integers.subtract(result, left, *constant);
                return;
            }
        }

        const auto right = context.get_operand(instruction, 1);

        switch (instruction.operation) {
            case opcode::add:
                integers.add(result, left, right);
                break;
            case opcode::subtract:
                integers.subtract(result, left, right);
                break;
            case opcode::multiply:
                integers.multiply(result, left, right);
                break;
            case opcode::divide_signed:
                integers.divide_signed(result, left, right);
                break;
            case opcode::divide_unsigned:
                integers.divide_unsigned(result, left, right);
                break;
            case opcode::remainder_signed:
                integers.remainder_signed(result, left, right);
                break;
            case opcode::remainder_unsigned:
                integers.remainder_unsigned(result, left, right);
                break;
            case opcode::bitwise_and:
                integers.bitwise_and(result, left, right);
                break;
            case opcode::bitwise_or:
                integers.bitwise_or(result, left, right);
                break;
            case opcode::bitwise_xor:
                integers.bitwise_xor(result, left, right);
                break;
            case opcode::shift_left:
                integers.shift_left(result, left, right);
                break;
            case opcode::shift_right_signed:
                integers.shift_right_signed(result, left, right);
                break;
            case opcode::shift_right_unsigned:
                integers.shift_right_unsigned(result, left, right);
                break;
            default:
                throw backend_exception("The instruction belongs to another domain.");
        }
    }
} // shade
