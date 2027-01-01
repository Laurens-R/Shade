//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "comparison_instructions.hpp"

#include <cstddef>
#include <utility>

#include "../instruction.hpp"

namespace shade {
    comparison_instructions::comparison_instructions(instruction_writer &writer) : p_writer(writer) {
    }

    register_number comparison_instructions::write_binary(const opcode operation, const register_number left, const register_number right) {
        return p_writer.write_with_result({.operation = operation, .type = p_writer.get_type(left)}, std::array{left, right}, bytecode_type::boolean);
    }

    register_number comparison_instructions::equal(const register_number left, const register_number right) {
        return write_binary(opcode::equal, left, right);
    }

    register_number comparison_instructions::not_equal(const register_number left, const register_number right) {
        return write_binary(opcode::not_equal, left, right);
    }

    register_number comparison_instructions::less_signed(const register_number left, const register_number right) {
        return write_binary(opcode::less_signed, left, right);
    }

    register_number comparison_instructions::less_equal_signed(const register_number left, const register_number right) {
        return write_binary(opcode::less_equal_signed, left, right);
    }

    register_number comparison_instructions::less_unsigned(const register_number left, const register_number right) {
        return write_binary(opcode::less_unsigned, left, right);
    }

    register_number comparison_instructions::less_equal_unsigned(const register_number left, const register_number right) {
        return write_binary(opcode::less_equal_unsigned, left, right);
    }

    register_number comparison_instructions::float_equal(const register_number left, const register_number right) {
        return write_binary(opcode::float_equal, left, right);
    }

    register_number comparison_instructions::float_not_equal(const register_number left, const register_number right) {
        return write_binary(opcode::float_not_equal, left, right);
    }

    register_number comparison_instructions::float_less(const register_number left, const register_number right) {
        return write_binary(opcode::float_less, left, right);
    }

    register_number comparison_instructions::float_less_equal(const register_number left, const register_number right) {
        return write_binary(opcode::float_less_equal, left, right);
    }

    register_number comparison_instructions::logical_not(const register_number value) {
        return p_writer.write_with_result({.operation = opcode::logical_not, .type = bytecode_type::boolean}, std::array{value}, bytecode_type::boolean);
    }

    register_number comparison_instructions::select(const register_number condition, const register_number if_true, const register_number if_false) {
        const auto type = p_writer.get_type(if_true);

        return p_writer.write_with_result({.operation = opcode::select, .type = type}, std::array{condition, if_true, if_false}, type);
    }

    std::optional<std::string> comparison_instructions::check_compared_type(const opcode operation, const bytecode_type type) {
        switch (operation) {
            case opcode::equal:
            case opcode::not_equal:
                if (is_floating_point(type) || is_simd(type)) {
                    return "The type must be an integer, a bool or an address.";
                }

                return std::nullopt;
            case opcode::less_signed:
            case opcode::less_equal_signed:
            case opcode::less_unsigned:
            case opcode::less_equal_unsigned:
                if (!is_integer(type)) {
                    return "The type must be an integer.";
                }

                return std::nullopt;
            case opcode::float_equal:
            case opcode::float_not_equal:
            case opcode::float_less:
            case opcode::float_less_equal:
                if (!is_floating_point(type)) {
                    return "The type must be a floating-point number.";
                }

                return std::nullopt;
            default:
                std::unreachable();
        }
    }

    std::optional<std::string> comparison_instructions::check_select(const typed_instruction &instruction) {
        if (instruction.get_operand_type(0) != bytecode_type::boolean) {
            return "The condition must be a bool.";
        }

        const auto type = instruction.current.type;

        if (is_simd(type)) {
            return "The values cannot be SIMD values.";
        }

        if (instruction.get_operand_type(1) != type || instruction.get_operand_type(2) != type || instruction.get_result_type() != type) {
            return "The values and the result must have the type of the instruction.";
        }

        return std::nullopt;
    }

    std::optional<std::string> comparison_instructions::check_types(const typed_instruction &instruction) {
        const auto &current = instruction.current;

        if (current.operation == opcode::select) {
            return check_select(instruction);
        }

        if (instruction.get_result_type() != bytecode_type::boolean) {
            return "The result must be a bool.";
        }

        if (current.operation == opcode::logical_not) {
            if (instruction.get_operand_type(0) != bytecode_type::boolean) {
                return "The operand must be a bool.";
            }

            return std::nullopt;
        }

        if (auto error = check_compared_type(current.operation, current.type)) {
            return error;
        }

        for (size_t index = 0; index < current.operand_count; ++index) {
            if (instruction.get_operand_type(index) != current.type) {
                return "The operands must have the type of the instruction.";
            }
        }

        return std::nullopt;
    }
} // shade
