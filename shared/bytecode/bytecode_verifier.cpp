//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "bytecode_verifier.hpp"

#include <cstddef>
#include <format>

#include "block_verifier.hpp"
#include "bytecode_number.hpp"
#include "instruction_verifier.hpp"
#include "opcode_table.hpp"
#include "register_verifier.hpp"
#include "verification_error.hpp"

namespace shade {
    namespace {
        /// The message with the place of the error in front of it.
        std::string describe(const bytecode_function &function, const verification_error &error) {
            if (!error.block) {
                return error.message;
            }

            const auto block = get_index(*error.block);

            if (!error.instruction_index) {
                return std::format("Block {}: {}", block, error.message);
            }

            const auto &instruction = function.blocks[block].instructions[*error.instruction_index];

            return std::format("Block {}, instruction {} ({}): {}", block, *error.instruction_index, get_properties(instruction.operation).name, error.message);
        }

        std::optional<verification_error> find_instruction_error(const bytecode_program &program, const bytecode_function &function) {
            for (size_t block_index = 0; block_index < function.blocks.size(); ++block_index) {
                const auto &instructions = function.blocks[block_index].instructions;

                for (size_t index = 0; index < instructions.size(); ++index) {
                    if (const auto message = instruction_verifier::find_error({.program = program, .function = function, .current = instructions[index]})) {
                        return verification_error{.message = *message, .block = create_number<block_number>(block_index), .instruction_index = index};
                    }
                }
            }

            return std::nullopt;
        }
    }

    std::optional<std::string> bytecode_verifier::find_error(const bytecode_program &program, const bytecode_function &function) {
        //each step relies on what the steps before it have checked
        if (const auto error = block_verifier::find_error(function)) {
            return describe(function, *error);
        }

        if (const auto error = find_instruction_error(program, function)) {
            return describe(function, *error);
        }

        if (const auto error = register_verifier::find_error(function)) {
            return describe(function, *error);
        }

        return std::nullopt;
    }

    std::optional<std::string> bytecode_verifier::find_error(const bytecode_program &program) {
        for (const auto &function : program.functions) {
            if (const auto error = find_error(program, function)) {
                return std::format("Function \"{}\": {}", function.name, *error);
            }
        }

        if (program.start_function && get_index(*program.start_function) >= program.functions.size()) {
            return "The start function does not exist.";
        }

        return std::nullopt;
    }
} // shade
