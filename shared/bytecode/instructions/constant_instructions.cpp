//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "constant_instructions.hpp"

#include <bit>
#include <limits>

#include "../instruction.hpp"

namespace shade {
    constant_instructions::constant_instructions(instruction_writer &writer) : p_writer(writer) {
    }

    register_number constant_instructions::write_constant(const bytecode_type type, const uint64_t bits) {
        return p_writer.write_with_result({.fixed_value = bits, .operation = opcode::constant, .type = type}, {}, type);
    }

    register_number constant_instructions::write_reference(const opcode operation, const uint32_t reference) {
        return p_writer.write_with_result({.reference = reference, .operation = operation}, {}, bytecode_type::address);
    }

    register_number constant_instructions::integer(const bytecode_type type, const uint64_t value) {
        const auto unused_bit_count = 64 - get_size(type) * 8;
        return write_constant(type, value & (std::numeric_limits<uint64_t>::max() >> unused_bit_count));
    }

    register_number constant_instructions::floating_point(const bytecode_type type, const double value) {
        if (type == bytecode_type::f32) {
            return write_constant(type, std::bit_cast<uint32_t>(static_cast<float>(value)));
        }
        return write_constant(type, std::bit_cast<uint64_t>(value));
    }

    register_number constant_instructions::boolean(const bool value) {
        return write_constant(bytecode_type::boolean, value ? 1 : 0);
    }

    register_number constant_instructions::address(const uint64_t value) {
        return write_constant(bytecode_type::address, value);
    }

    register_number constant_instructions::slot_address(const slot_number slot) {
        return write_reference(opcode::slot_address, static_cast<uint32_t>(slot));
    }

    register_number constant_instructions::variable_address(const variable_number variable) {
        return write_reference(opcode::variable_address, static_cast<uint32_t>(variable));
    }

    register_number constant_instructions::data_address(const data_number data) {
        return write_reference(opcode::data_address, static_cast<uint32_t>(data));
    }

    register_number constant_instructions::function_address(const function_number function) {
        return write_reference(opcode::function_address, static_cast<uint32_t>(function));
    }

    register_number constant_instructions::offset_address(const register_number address, const uint64_t offset) {
        return p_writer.write_with_result({.fixed_value = offset, .operation = opcode::offset_address}, std::array{address}, bytecode_type::address);
    }

    register_number constant_instructions::element_address(const register_number address, const register_number index, const uint64_t element_size) {
        return p_writer.write_with_result({.fixed_value = element_size, .operation = opcode::element_address}, std::array{address, index}, bytecode_type::address);
    }

    std::optional<std::string> constant_instructions::check_constant(const typed_instruction &instruction) {
        if (is_simd(instruction.current.type)) {
            return "A SIMD value cannot be a constant of this kind.";
        }

        if (instruction.get_result_type() != instruction.current.type) {
            return "The result must have the type of the instruction.";
        }

        if (instruction.current.type == bytecode_type::boolean && instruction.current.fixed_value > 1) {
            return "The value of a bool must be 0 or 1.";
        }

        const auto bit_count = get_size(instruction.current.type) * 8;

        if (bit_count < 64 && instruction.current.fixed_value >> bit_count != 0) {
            return "The value has bits outside its type.";
        }

        return std::nullopt;
    }

    std::optional<std::string> constant_instructions::check_types(const typed_instruction &instruction) {
        const auto operation = instruction.current.operation;

        if (operation == opcode::constant) {
            return check_constant(instruction);
        }

        const auto has_base_address = operation == opcode::offset_address || operation == opcode::element_address;

        if (has_base_address && instruction.get_operand_type(0) != bytecode_type::address) {
            return "The first operand must be an address.";
        }

        if (operation == opcode::element_address && instruction.get_operand_type(1) != bytecode_type::i64) {
            return "The index must be an i64.";
        }

        if (instruction.get_result_type() != bytecode_type::address) {
            return "The result must be an address.";
        }

        return std::nullopt;
    }
} // shade
