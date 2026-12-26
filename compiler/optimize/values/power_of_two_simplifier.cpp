//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "power_of_two_simplifier.hpp"

#include <array>
#include <bit>
#include <cstdint>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/opcode.hpp>

namespace shade {
    namespace {
        bool replace_calculation(value_context &context, instruction &instruction, const opcode operation, const register_number left, const uint64_t right) {
            const auto constant = context.add_constant(instruction.type, right);

            if (!constant) {
                return false;
            }

            instruction.operation = operation;
            context.set_operands(instruction, std::array{left, *constant});

            return true;
        }
    }

    bool power_of_two_simplifier::simplify(value_context &context, instruction &instruction) {
        const auto operation = instruction.operation;

        if (operation != opcode::multiply && operation != opcode::divide_unsigned && operation != opcode::remainder_unsigned) {
            return false;
        }

        auto left = context.get_operands(instruction)[0];
        auto power = context.find_constant(context.get_operands(instruction)[1]);

        if (!power && operation == opcode::multiply) {
            power = context.find_constant(left);
            left = context.get_operands(instruction)[1];
        }

        if (!power || !std::has_single_bit(*power)) {
            return false;
        }

        if (operation == opcode::remainder_unsigned) {
            return replace_calculation(context, instruction, opcode::bitwise_and, left, *power - 1);
        }

        return replace_calculation(context, instruction, operation == opcode::multiply ? opcode::shift_left : opcode::shift_right_unsigned, left, static_cast<uint64_t>(std::countr_zero(*power)));
    }
} // shade
