//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "float_lowering.hpp"

#include <shared/bytecode/opcode.hpp>

#include "../../../backend_exception.hpp"

namespace shade {
    void float_lowering::lower(lowering_context &context, const instruction &instruction) {
        const auto &floats = context.code.floats;
        const auto result = context.get_result(instruction);
        const auto left = context.get_operand(instruction, 0);

        //this has one operand
        if (instruction.operation == opcode::float_negate) {
            floats.negate(result, left);
            return;
        }

        const auto right = context.get_operand(instruction, 1);

        switch (instruction.operation) {
            case opcode::float_add:
                floats.add(result, left, right);
                break;
            case opcode::float_subtract:
                floats.subtract(result, left, right);
                break;
            case opcode::float_multiply:
                floats.multiply(result, left, right);
                break;
            case opcode::float_divide:
                floats.divide(result, left, right);
                break;
            case opcode::float_remainder:
                floats.remainder(result, left, right);
                break;
            default:
                throw backend_exception("The instruction belongs to another domain.");
        }
    }
} // shade
