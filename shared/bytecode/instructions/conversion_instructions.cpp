//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "conversion_instructions.hpp"

#include <format>
#include <utility>

#include "../instruction.hpp"

namespace shade {
    conversion_instructions::conversion_instructions(instruction_writer &writer) : p_writer(writer) {
    }

    register_number conversion_instructions::write_conversion(const opcode operation, const register_number value, const bytecode_type type) {
        return p_writer.write_with_result({.operation = operation, .type = type}, std::array{value}, type);
    }

    register_number conversion_instructions::extend_signed(const register_number value, const bytecode_type type) {
        return write_conversion(opcode::extend_signed, value, type);
    }

    register_number conversion_instructions::extend_unsigned(const register_number value, const bytecode_type type) {
        return write_conversion(opcode::extend_unsigned, value, type);
    }

    register_number conversion_instructions::truncate(const register_number value, const bytecode_type type) {
        return write_conversion(opcode::truncate, value, type);
    }

    register_number conversion_instructions::signed_to_float(const register_number value, const bytecode_type type) {
        return write_conversion(opcode::signed_to_float, value, type);
    }

    register_number conversion_instructions::unsigned_to_float(const register_number value, const bytecode_type type) {
        return write_conversion(opcode::unsigned_to_float, value, type);
    }

    register_number conversion_instructions::float_to_signed(const register_number value, const bytecode_type type) {
        return write_conversion(opcode::float_to_signed, value, type);
    }

    register_number conversion_instructions::float_to_unsigned(const register_number value, const bytecode_type type) {
        return write_conversion(opcode::float_to_unsigned, value, type);
    }

    register_number conversion_instructions::float_extend(const register_number value) {
        return write_conversion(opcode::float_extend, value, bytecode_type::f64);
    }

    register_number conversion_instructions::float_truncate(const register_number value) {
        return write_conversion(opcode::float_truncate, value, bytecode_type::f32);
    }

    register_number conversion_instructions::integer_to_address(const register_number value) {
        return write_conversion(opcode::integer_to_address, value, bytecode_type::address);
    }

    std::optional<std::string> conversion_instructions::check_extension(const bytecode_type from, const bytecode_type to) {
        if (!is_integer(from)) {
            return "The operand must be an integer.";
        }

        if (!is_integer(to)) {
            return "The result must be an integer.";
        }

        if (get_size(to) <= get_size(from)) {
            return "The result must be larger than the operand.";
        }

        return std::nullopt;
    }

    std::optional<std::string> conversion_instructions::check_unsigned_extension(const bytecode_type from, const bytecode_type to) {
        if (is_integer(from)) {
            return check_extension(from, to);
        }

        if (from != bytecode_type::boolean) {
            return "The operand must be an integer or a bool.";
        }

        //a bool has the size of an i8, but fits in every integer
        if (!is_integer(to)) {
            return "The result must be an integer.";
        }

        return std::nullopt;
    }

    std::optional<std::string> conversion_instructions::check_truncation(const bytecode_type from, const bytecode_type to) {
        if (!is_integer(from)) {
            return "The operand must be an integer.";
        }

        if (!is_integer(to)) {
            return "The result must be an integer.";
        }

        if (get_size(to) >= get_size(from)) {
            return "The result must be smaller than the operand.";
        }

        return std::nullopt;
    }

    std::optional<std::string> conversion_instructions::check_integer_to_float(const bytecode_type from, const bytecode_type to) {
        if (!is_integer(from)) {
            return "The operand must be an integer.";
        }

        if (!is_floating_point(to)) {
            return "The result must be a floating-point number.";
        }

        return std::nullopt;
    }

    std::optional<std::string> conversion_instructions::check_float_to_integer(const bytecode_type from, const bytecode_type to) {
        if (!is_floating_point(from)) {
            return "The operand must be a floating-point number.";
        }

        if (!is_integer(to)) {
            return "The result must be an integer.";
        }

        return std::nullopt;
    }

    std::optional<std::string> conversion_instructions::check_fixed_types(const bytecode_type from, const bytecode_type to, const bytecode_type expected_from, const bytecode_type expected_to) {
        if (from != expected_from) {
            return std::format("The operand must be an {}.", get_name(expected_from));
        }

        if (to != expected_to) {
            return std::format("The result must be an {}.", get_name(expected_to));
        }

        return std::nullopt;
    }

    std::optional<std::string> conversion_instructions::check_types(const typed_instruction &instruction) {
        const auto operation = instruction.current.operation;
        const auto from = instruction.get_operand_type(0);
        const auto to = instruction.get_result_type();

        //the type of integer_to_address is not used, because it is always the same
        if (operation != opcode::integer_to_address && to != instruction.current.type) {
            return "The result must have the type of the instruction.";
        }

        switch (operation) {
            case opcode::extend_signed:
                return check_extension(from, to);
            case opcode::extend_unsigned:
                return check_unsigned_extension(from, to);
            case opcode::truncate:
                return check_truncation(from, to);
            case opcode::signed_to_float:
            case opcode::unsigned_to_float:
                return check_integer_to_float(from, to);
            case opcode::float_to_signed:
            case opcode::float_to_unsigned:
                return check_float_to_integer(from, to);
            case opcode::float_extend:
                return check_fixed_types(from, to, bytecode_type::f32, bytecode_type::f64);
            case opcode::float_truncate:
                return check_fixed_types(from, to, bytecode_type::f64, bytecode_type::f32);
            case opcode::integer_to_address:
                return check_fixed_types(from, to, bytecode_type::i64, bytecode_type::address);
            default:
                std::unreachable();
        }
    }
} // shade
