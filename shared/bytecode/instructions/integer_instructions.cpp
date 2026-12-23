//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "integer_instructions.hpp"

#include <cstddef>

#include "../bytecode_type.hpp"
#include "../instruction.hpp"

namespace shade {
    integer_instructions::integer_instructions(instruction_writer &writer) : p_writer(writer) {
    }

    register_number integer_instructions::write_unary(const opcode operation, const register_number value) {
        const auto type = p_writer.get_type(value);
        return p_writer.write_with_result({.operation = operation, .type = type}, std::array{value}, type);
    }

    register_number integer_instructions::write_binary(const opcode operation, const register_number left, const register_number right) {
        const auto type = p_writer.get_type(left);
        return p_writer.write_with_result({.operation = operation, .type = type}, std::array{left, right}, type);
    }

    register_number integer_instructions::add(const register_number left, const register_number right) {
        return write_binary(opcode::add, left, right);
    }

    register_number integer_instructions::subtract(const register_number left, const register_number right) {
        return write_binary(opcode::subtract, left, right);
    }

    register_number integer_instructions::multiply(const register_number left, const register_number right) {
        return write_binary(opcode::multiply, left, right);
    }

    register_number integer_instructions::negate(const register_number value) {
        return write_unary(opcode::negate, value);
    }

    register_number integer_instructions::divide_signed(const register_number left, const register_number right) {
        return write_binary(opcode::divide_signed, left, right);
    }

    register_number integer_instructions::divide_unsigned(const register_number left, const register_number right) {
        return write_binary(opcode::divide_unsigned, left, right);
    }

    register_number integer_instructions::remainder_signed(const register_number left, const register_number right) {
        return write_binary(opcode::remainder_signed, left, right);
    }

    register_number integer_instructions::remainder_unsigned(const register_number left, const register_number right) {
        return write_binary(opcode::remainder_unsigned, left, right);
    }

    register_number integer_instructions::bitwise_and(const register_number left, const register_number right) {
        return write_binary(opcode::bitwise_and, left, right);
    }

    register_number integer_instructions::bitwise_or(const register_number left, const register_number right) {
        return write_binary(opcode::bitwise_or, left, right);
    }

    register_number integer_instructions::bitwise_xor(const register_number left, const register_number right) {
        return write_binary(opcode::bitwise_xor, left, right);
    }

    register_number integer_instructions::bitwise_not(const register_number value) {
        return write_unary(opcode::bitwise_not, value);
    }

    register_number integer_instructions::shift_left(const register_number value, const register_number count) {
        return write_binary(opcode::shift_left, value, count);
    }

    register_number integer_instructions::shift_right_signed(const register_number value, const register_number count) {
        return write_binary(opcode::shift_right_signed, value, count);
    }

    register_number integer_instructions::shift_right_unsigned(const register_number value, const register_number count) {
        return write_binary(opcode::shift_right_unsigned, value, count);
    }

    std::optional<std::string> integer_instructions::check_types(const typed_instruction &instruction) {
        const auto type = instruction.current.type;

        if (!is_integer(type)) {
            return "The type must be an integer.";
        }

        for (size_t index = 0; index < instruction.current.operand_count; ++index) {
            if (instruction.get_operand_type(index) != type) {
                return "The operands must have the type of the instruction.";
            }
        }

        if (instruction.get_result_type() != type) {
            return "The result must have the type of the instruction.";
        }

        return std::nullopt;
    }
} // shade
