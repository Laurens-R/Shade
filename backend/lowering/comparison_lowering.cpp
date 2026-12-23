//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "comparison_lowering.hpp"

#include <shared/bytecode/opcode.hpp>

#include "../backend_exception.hpp"
#include "../machine/comparison_kind.hpp"

namespace shade {
    void comparison_lowering::lower(lowering_context &context, const instruction &instruction) {
        const auto &comparisons = context.code.comparisons;
        const auto result = context.get_result(instruction);
        const auto left = context.get_operand(instruction, 0);

        //this has one operand
        if (instruction.operation == opcode::logical_not) {
            comparisons.compare(integer_comparison::equal, result, left, context.create_constant(machine_type::i8, 0));
            return;
        }

        const auto right = context.get_operand(instruction, 1);

        switch (instruction.operation) {
            case opcode::equal:
                comparisons.compare(integer_comparison::equal, result, left, right);
                break;
            case opcode::not_equal:
                comparisons.compare(integer_comparison::not_equal, result, left, right);
                break;
            case opcode::less_signed:
                comparisons.compare(integer_comparison::less_signed, result, left, right);
                break;
            case opcode::less_equal_signed:
                comparisons.compare(integer_comparison::less_equal_signed, result, left, right);
                break;
            case opcode::less_unsigned:
                comparisons.compare(integer_comparison::less_unsigned, result, left, right);
                break;
            case opcode::less_equal_unsigned:
                comparisons.compare(integer_comparison::less_equal_unsigned, result, left, right);
                break;
            case opcode::float_equal:
                comparisons.compare(float_comparison::equal, result, left, right);
                break;
            case opcode::float_not_equal:
                comparisons.compare(float_comparison::not_equal, result, left, right);
                break;
            case opcode::float_less:
                comparisons.compare(float_comparison::less, result, left, right);
                break;
            case opcode::float_less_equal:
                comparisons.compare(float_comparison::less_equal, result, left, right);
                break;
            default:
                throw backend_exception("The instruction belongs to another domain.");
        }
    }
} // shade
