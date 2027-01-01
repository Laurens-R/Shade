//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "instruction_writer.hpp"

#include <algorithm>
#include <cstddef>

#include "opcode_table.hpp"

namespace shade {
    instruction_writer::instruction_writer(bytecode_program &program, const function_number function) : p_program(program), p_function(function) {
    }

    position_number instruction_writer::add_position() {
        auto &positions = get_function().positions;

        if (positions.empty() || positions.back() != p_position) {
            positions.push_back(p_position);
        }

        return create_number<position_number>(positions.size() - 1);
    }

    void instruction_writer::append(instruction instruction, const std::span<const register_number> operands) {
        auto &function = get_function();

        instruction.first_operand = static_cast<uint32_t>(function.operands.size());
        instruction.operand_count = static_cast<uint16_t>(operands.size());
        function.operands.insert(function.operands.end(), operands.begin(), operands.end());

        if (get_properties(instruction.operation).needs_position) {
            instruction.position = add_position();
        }

        auto &instructions = function.blocks[get_index(p_block)].instructions;

        if (p_instruction_index) {
            instructions.insert(instructions.begin() + static_cast<std::ptrdiff_t>(*p_instruction_index), instruction);
            ++*p_instruction_index;
        } else {
            instructions.push_back(instruction);
        }
    }

    const bytecode_program &instruction_writer::get_program() const {
        return p_program;
    }

    bytecode_function &instruction_writer::get_function() const {
        return p_program.functions[get_index(p_function)];
    }

    block_number instruction_writer::get_block() const {
        return p_block;
    }

    void instruction_writer::set_block(const block_number block) {
        p_block = block;
    }

    void instruction_writer::set_instruction_index(const std::optional<size_t> instruction_index) {
        p_instruction_index = instruction_index;
    }

    std::optional<size_t> instruction_writer::get_instruction_index() const {
        return p_instruction_index;
    }

    void instruction_writer::set_position(const bytecode_position &position) {
        p_position = position;
    }

    signature_number instruction_writer::add_signature(const function_signature &signature) {
        auto &signatures = p_program.signatures;
        const auto existing = std::ranges::find(signatures, signature);
        const auto number = create_number<signature_number>(static_cast<size_t>(existing - signatures.begin()));

        if (existing == signatures.end()) {
            signatures.push_back(signature);
        }

        return number;
    }

    simd_data_number instruction_writer::add_simd_data(const std::span<const uint8_t> row) {
        return p_program.simd_rows.add(row);
    }

    bytecode_type instruction_writer::get_type(const register_number value) const {
        return get_function().register_types[get_index(value)];
    }

    register_number instruction_writer::add_register(const bytecode_type type) {
        auto &types = get_function().register_types;
        types.push_back(type);

        return create_number<register_number>(types.size() - 1);
    }

    void instruction_writer::write(const instruction &instruction, const std::span<const register_number> operands) {
        append(instruction, operands);
    }

    register_number instruction_writer::write_with_result(instruction instruction, const std::span<const register_number> operands, const bytecode_type result_type) {
        instruction.result = add_register(result_type);
        instruction.result_count = 1;
        append(instruction, operands);

        return instruction.result;
    }

    std::vector<register_number> instruction_writer::write_with_results(instruction instruction, const std::span<const register_number> operands, const std::vector<bytecode_type> &result_types) {
        std::vector<register_number> results;

        for (const auto type : result_types) {
            results.push_back(add_register(type));
        }

        if (!results.empty()) {
            instruction.result = results.front();
            instruction.result_count = static_cast<uint8_t>(results.size());
        }

        append(instruction, operands);

        return results;
    }

    void instruction_writer::write_with_targets(instruction instruction, const std::span<const register_number> operands, const std::span<const jump_target> targets) {
        auto &function = get_function();
        instruction.reference = static_cast<uint32_t>(function.targets.size());

        for (const auto &target : targets) {
            function.targets.push_back({
                .block = target.block,
                .first_argument = static_cast<uint32_t>(function.operands.size()),
                .argument_count = static_cast<uint32_t>(target.arguments.size())
            });
            function.operands.insert(function.operands.end(), target.arguments.begin(), target.arguments.end());
        }

        append(instruction, operands);
    }
} // shade
