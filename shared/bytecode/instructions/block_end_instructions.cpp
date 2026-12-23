//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "block_end_instructions.hpp"

#include <cstddef>
#include <utility>

#include "../bytecode_type.hpp"
#include "../instruction.hpp"

namespace shade {
    block_end_instructions::block_end_instructions(instruction_writer &writer) : p_writer(writer) {
    }

    void block_end_instructions::jump(const block_number block, const std::vector<register_number> &arguments) {
        p_writer.write_with_targets({.operation = opcode::jump}, {}, std::array{jump_target{.block = block, .arguments = arguments}});
    }

    void block_end_instructions::branch(const register_number condition, const jump_target &if_true, const jump_target &if_false) {
        p_writer.write_with_targets({.operation = opcode::branch}, std::array{condition}, std::array{if_true, if_false});
    }

    void block_end_instructions::return_values(const std::vector<register_number> &values) {
        p_writer.write({.operation = opcode::return_values}, values);
    }

    void block_end_instructions::exit(const register_number code) {
        p_writer.write({.operation = opcode::exit}, std::array{code});
    }

    std::optional<std::string> block_end_instructions::check_returned_types(const typed_instruction &instruction) {
        const auto &results = instruction.function.signature.results;

        if (instruction.current.operand_count != results.size()) {
            return "The number of values must be that of the results of the function.";
        }

        for (size_t index = 0; index < results.size(); ++index) {
            if (instruction.get_operand_type(index) != results[index]) {
                return "The values must have the types of the results of the function.";
            }
        }

        return std::nullopt;
    }

    std::optional<std::string> block_end_instructions::check_types(const typed_instruction &instruction) {
        switch (instruction.current.operation) {
            case opcode::jump:
                break;
            case opcode::branch:
                if (instruction.get_operand_type(0) != bytecode_type::boolean) {
                    return "The condition must be a bool.";
                }

                break;
            case opcode::return_values:
                return check_returned_types(instruction);
            case opcode::exit:
                if (instruction.get_operand_type(0) != bytecode_type::i32) {
                    return "The code must be an i32.";
                }

                break;
            default:
                std::unreachable();
        }

        return std::nullopt;
    }
} // shade
