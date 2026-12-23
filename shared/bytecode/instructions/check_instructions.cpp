//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "check_instructions.hpp"

#include <utility>

#include "../bytecode_type.hpp"
#include "../instruction.hpp"

namespace shade {
    check_instructions::check_instructions(instruction_writer &writer) : p_writer(writer) {
    }

    void check_instructions::check_null(const register_number address) {
        p_writer.write({.operation = opcode::check_null}, std::array{address});
    }

    void check_instructions::check_bounds(const register_number index, const register_number length) {
        p_writer.write({.operation = opcode::check_bounds}, std::array{index, length});
    }

    void check_instructions::check_divisor(const register_number divisor) {
        p_writer.write({.operation = opcode::check_divisor, .type = p_writer.get_type(divisor)}, std::array{divisor});
    }

    void check_instructions::check_released(const register_number address) {
        p_writer.write({.operation = opcode::check_released}, std::array{address});
    }

    void check_instructions::check(const register_number condition, const runtime_error_kind error) {
        p_writer.write({.reference = std::to_underlying(error), .operation = opcode::check}, std::array{condition});
    }

    std::optional<std::string> check_instructions::check_types(const typed_instruction &instruction) {
        const auto type = instruction.get_operand_type(0);

        switch (instruction.current.operation) {
            case opcode::check_null:
            case opcode::check_released:
                if (type != bytecode_type::address) {
                    return "The operand must be an address.";
                }

                break;
            case opcode::check_bounds:
                if (type != bytecode_type::i64 || instruction.get_operand_type(1) != bytecode_type::i64) {
                    return "The index and the length must be an i64.";
                }

                break;
            case opcode::check_divisor:
                if (!is_integer(instruction.current.type)) {
                    return "The type must be an integer.";
                }

                if (type != instruction.current.type) {
                    return "The operand must have the type of the instruction.";
                }

                break;
            case opcode::check:
                if (type != bytecode_type::boolean) {
                    return "The condition must be a bool.";
                }

                break;
            default:
                std::unreachable();
        }

        return std::nullopt;
    }
} // shade
