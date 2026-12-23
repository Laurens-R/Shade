//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "memory_instructions.hpp"

#include <utility>

#include "../instruction.hpp"

namespace shade {
    memory_instructions::memory_instructions(instruction_writer &writer) : p_writer(writer) {
    }

    register_number memory_instructions::load(const bytecode_type type, const register_number address, const uint64_t offset) {
        return p_writer.write_with_result({.fixed_value = offset, .operation = opcode::load, .type = type}, std::array{address}, type);
    }

    void memory_instructions::store(const register_number address, const register_number value, const uint64_t offset) {
        p_writer.write({.fixed_value = offset, .operation = opcode::store, .type = p_writer.get_type(value)}, std::array{address, value});
    }

    void memory_instructions::copy_memory(const register_number target, const register_number source, const register_number size) {
        p_writer.write({.operation = opcode::copy_memory}, std::array{target, source, size});
    }

    void memory_instructions::clear_memory(const register_number target, const register_number size) {
        p_writer.write({.operation = opcode::clear_memory}, std::array{target, size});
    }

    std::optional<std::string> memory_instructions::check_load(const typed_instruction &instruction) {
        if (instruction.get_result_type() != instruction.current.type) {
            return "The result must have the type of the instruction.";
        }
        return std::nullopt;
    }

    std::optional<std::string> memory_instructions::check_store(const typed_instruction &instruction) {
        if (instruction.get_operand_type(1) != instruction.current.type) {
            return "The value must have the type of the instruction.";
        }
        return std::nullopt;
    }

    std::optional<std::string> memory_instructions::check_copy_memory(const typed_instruction &instruction) {
        if (instruction.get_operand_type(1) != bytecode_type::address) {
            return "The source must be an address.";
        }

        if (instruction.get_operand_type(2) != bytecode_type::i64) {
            return "The size must be an i64.";
        }

        return std::nullopt;
    }

    std::optional<std::string> memory_instructions::check_clear_memory(const typed_instruction &instruction) {
        if (instruction.get_operand_type(1) != bytecode_type::i64) {
            return "The size must be an i64.";
        }
        return std::nullopt;
    }

    std::optional<std::string> memory_instructions::check_types(const typed_instruction &instruction) {
        if (instruction.get_operand_type(0) != bytecode_type::address) {
            return "The first operand must be an address.";
        }

        switch (instruction.current.operation) {
            case opcode::load: return check_load(instruction);
            case opcode::store: return check_store(instruction);
            case opcode::copy_memory: return check_copy_memory(instruction);
            case opcode::clear_memory: return check_clear_memory(instruction);
            default: std::unreachable();
        }
    }
} // shade
