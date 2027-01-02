//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "bytecode_verifier.hpp"

#include <cstddef>
#include <format>
#include <utility>

#include "block_verifier.hpp"
#include "bytecode_number.hpp"
#include "external_function_verifier.hpp"
#include "function_signature.hpp"
#include "host_function_verifier.hpp"
#include "instruction_verifier.hpp"
#include "opcode_table.hpp"
#include "register_verifier.hpp"
#include "struct_description_verifier.hpp"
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

    std::optional<std::string> bytecode_verifier::find_entry_function_error(const bytecode_program &program) {
        for (const auto &[function, name] : {std::pair{program.start_function, "start"}, std::pair{program.end_function, "end"}}) {
            if (!function) {
                continue;
            }

            if (get_index(*function) >= program.functions.size()) {
                return std::format("The {} function does not exist.", name);
            }

            const auto &signature = program.functions[get_index(*function)].signature;

            if (signature != function_signature{}) {
                return std::format("The {} function cannot have parameters or results.", name);
            }
        }

        if (!program.tests.empty() && !program.is_test_build) {
            return "Only a test build can have tests.";
        }

        for (const auto &test : program.tests) {
            if (get_index(test.function) >= program.functions.size()) {
                return std::format("The function of the test \"{}\" does not exist.", test.path);
            }

            if (program.functions[get_index(test.function)].signature != function_signature{}) {
                return std::format("The test \"{}\" cannot have parameters or results.", test.path);
            }
        }

        return std::nullopt;
    }

    std::optional<std::string> bytecode_verifier::find_declaration_error(const bytecode_program &program) {
        for (const auto &function : program.external_functions) {
            if (const auto error = external_function_verifier::find_error(function)) {
                return std::format("External function \"{}\": {}", function.declaration.path, *error);
            }
        }

        for (const auto &callable : program.callable_functions) {
            if (get_index(callable.function) >= program.functions.size()) {
                return std::format("The function \"{}\" for the host does not exist.", callable.declaration.path);
            }
        }

        for (const auto &type : program.function_types) {
            if (get_index(type.function) >= program.functions.size()) {
                return std::format("The function for the type `{}` of the host does not exist.", type.name);
            }
        }

        return struct_description_verifier::find_error(program);
    }

    std::optional<std::string> bytecode_verifier::find_error(const bytecode_program &program) {
        //the calls use what is said about external functions
        if (const auto error = find_declaration_error(program)) {
            return error;
        }

        if (const auto error = host_function_verifier::find_error(program)) {
            return error;
        }

        for (const auto &function : program.functions) {
            if (const auto error = find_error(program, function)) {
                return std::format("Function \"{}\": {}", function.name, *error);
            }
        }

        return find_entry_function_error(program);
    }
} // shade
