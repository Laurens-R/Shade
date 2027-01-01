//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "block_verifier.hpp"

#include <cstddef>
#include <format>

#include "block_targets.hpp"
#include "instruction_verifier.hpp"
#include "opcode_table.hpp"

namespace shade {
    std::optional<std::string> block_verifier::check_signature(const bytecode_function &function) {
        if (function.signature.results.size() > 2) {
            return "The function has more than two results.";
        }

        if (!function.signature.has_possible_results()) {
            return "A SIMD value must be the only result of a function.";
        }

        if (function.blocks.empty()) {
            return "The function has no blocks.";
        }

        return std::nullopt;
    }

    std::optional<verification_error> block_verifier::check_parameters(const bytecode_function &function) {
        for (size_t index = 0; index < function.blocks.size(); ++index) {
            if (!instruction_verifier::do_registers_exist(function, function.blocks[index].parameters)) {
                return verification_error{.message = "A parameter refers to a register that does not exist.", .block = create_number<block_number>(index)};
            }
        }

        const auto &parameters = function.blocks[0].parameters;
        const auto types = function.signature.get_argument_types();
        const block_number first_block{0};

        if (parameters.size() != types.size()) {
            return verification_error{.message = "The number of parameters is not that of the function.", .block = first_block};
        }

        for (size_t index = 0; index < parameters.size(); ++index) {
            if (function.register_types[get_index(parameters[index])] != types[index]) {
                return verification_error{.message = "The parameters must have the types of the parameters of the function.", .block = first_block};
            }
        }

        return std::nullopt;
    }

    std::optional<verification_error> block_verifier::check_end(const bytecode_function &function, const block_number block) {
        const auto &instructions = function.blocks[get_index(block)].instructions;

        if (instructions.empty()) {
            return verification_error{.message = "The block has no instructions.", .block = block};
        }

        for (size_t index = 0; index < instructions.size() - 1; ++index) {
            if (ends_block(instructions[index].operation)) {
                return verification_error{.message = "Only the last instruction can end the block.", .block = block, .instruction_index = index};
            }
        }

        if (!ends_block(instructions.back().operation)) {
            return verification_error{.message = "The last instruction does not end the block.", .block = block};
        }

        return std::nullopt;
    }

    std::optional<std::string> block_verifier::check_targets(const bytecode_function &function, const instruction &instruction) {
        const size_t target_count = get_properties(instruction.operation).target_count;

        if (target_count > 0 && instruction.reference + target_count > function.targets.size()) {
            return "The instruction refers to a target that does not exist.";
        }

        for (const auto &target : get_targets(function, instruction)) {
            if (auto message = check_target(function, target)) {
                return message;
            }
        }

        return std::nullopt;
    }

    std::optional<std::string> block_verifier::check_target(const bytecode_function &function, const block_target &target) {
        const auto block = get_index(target.block);

        if (block >= function.blocks.size()) {
            return std::format("Block {} does not exist.", block);
        }

        if (block == 0) {
            return "An instruction cannot continue with the first block.";
        }

        if (size_t{target.first_argument} + target.argument_count > function.operands.size()) {
            return "The arguments are outside the list of operands.";
        }

        const auto arguments = function.get_arguments(target);
        const auto &parameters = function.blocks[block].parameters;

        if (!instruction_verifier::do_registers_exist(function, arguments)) {
            return "An argument refers to a register that does not exist.";
        }

        if (arguments.size() != parameters.size()) {
            return std::format("The number of arguments is not the number of parameters of block {}.", block);
        }

        for (size_t index = 0; index < arguments.size(); ++index) {
            if (function.register_types[get_index(arguments[index])] != function.register_types[get_index(parameters[index])]) {
                return std::format("The arguments must have the types of the parameters of block {}.", block);
            }
        }

        return std::nullopt;
    }

    std::optional<verification_error> block_verifier::find_error(const bytecode_function &function) {
        if (const auto message = check_signature(function)) {
            return verification_error{.message = *message};
        }

        if (auto error = check_parameters(function)) {
            return error;
        }

        for (size_t index = 0; index < function.blocks.size(); ++index) {
            const auto block = create_number<block_number>(index);

            if (auto error = check_end(function, block)) {
                return error;
            }

            //only the last instruction can have targets, because every instruction with targets ends a block
            const auto &instructions = function.blocks[index].instructions;

            if (const auto message = check_targets(function, instructions.back())) {
                return verification_error{.message = *message, .block = block, .instruction_index = instructions.size() - 1};
            }
        }

        return std::nullopt;
    }
} // shade
