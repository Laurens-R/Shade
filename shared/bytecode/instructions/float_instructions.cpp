//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "float_instructions.hpp"

#include <cstddef>

#include "../bytecode_type.hpp"
#include "../instruction.hpp"

namespace shade {
    float_instructions::float_instructions(instruction_writer &writer) : p_writer(writer) {
    }

    register_number float_instructions::write_binary(const opcode operation, const register_number left, const register_number right) {
        const auto type = p_writer.get_type(left);

        return p_writer.write_with_result({.operation = operation, .type = type}, std::array{left, right}, type);
    }

    register_number float_instructions::add(const register_number left, const register_number right) {
        return write_binary(opcode::float_add, left, right);
    }

    register_number float_instructions::subtract(const register_number left, const register_number right) {
        return write_binary(opcode::float_subtract, left, right);
    }

    register_number float_instructions::multiply(const register_number left, const register_number right) {
        return write_binary(opcode::float_multiply, left, right);
    }

    register_number float_instructions::divide(const register_number left, const register_number right) {
        return write_binary(opcode::float_divide, left, right);
    }

    register_number float_instructions::remainder(const register_number left, const register_number right) {
        return write_binary(opcode::float_remainder, left, right);
    }

    register_number float_instructions::negate(const register_number value) {
        const auto type = p_writer.get_type(value);

        return p_writer.write_with_result({.operation = opcode::float_negate, .type = type}, std::array{value}, type);
    }

    std::optional<std::string> float_instructions::check_types(const typed_instruction &instruction) {
        const auto type = instruction.current.type;

        if (!is_floating_point(type)) {
            return "The type must be a floating-point number.";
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
