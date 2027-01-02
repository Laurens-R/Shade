//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "round_copier.hpp"

#include <algorithm>
#include <cstdint>
#include <utility>

#include <shared/bytecode/block_targets.hpp>
#include <shared/bytecode/bytecode_block.hpp>
#include <shared/bytecode/bytecode_size.hpp>
#include <shared/bytecode/opcode.hpp>
#include <shared/bytecode/opcode_properties.hpp>

namespace shade {
    std::optional<std::vector<block_number>> round_copier::find_blocks(const bytecode_function &function, const loop_structure &loops, const size_t loop, const counted_loop &counted) {
        const auto first_block = loops.get_loops()[loop].first_block;
        auto blocks = loops.get_loops()[loop].blocks;

        //also goes through the blocks that are added
        for (size_t index = 0; index < blocks.size(); ++index) {
            if (blocks[index] == first_block) {
                continue;
            }

            for (const auto &target : get_targets(function, function.blocks[get_index(blocks[index])].instructions.back())) {
                if (std::ranges::contains(blocks, target.block)) {
                    continue;
                }

                //only a path that never comes back to the other code belongs to the round
                if (!loops.get_dominance().dominates(counted.body, target.block)) {
                    return std::nullopt;
                }

                blocks.push_back(target.block);
            }
        }

        return blocks;
    }

    round_copier::round_copier(bytecode_function &function, const block_number first_block, std::vector<block_number> blocks) : p_function(function), p_first_block(first_block), p_blocks(std::move(blocks)) {
        p_new_blocks.reserve(function.blocks.size());
        p_new_registers.reserve(function.register_types.size());

        for (size_t index = 0; index < function.blocks.size(); ++index) {
            p_new_blocks.push_back(create_number<block_number>(index));
        }

        for (size_t index = 0; index < function.register_types.size(); ++index) {
            p_new_registers.push_back(create_number<register_number>(index));
        }
    }

    size_t round_copier::get_round_size() const {
        size_t size = 0;

        for (const auto block : p_blocks) {
            size += bytecode_size::get_size(p_function, p_function.blocks[get_index(block)]);
        }

        return size;
    }

    block_number round_copier::get_new_block(const size_t round) const {
        return create_number<block_number>(p_function.blocks.size() + round * p_blocks.size());
    }

    uint32_t round_copier::copy_operands(const size_t first_operand, const size_t count) {
        const auto new_first_operand = static_cast<uint32_t>(p_function.operands.size());

        for (size_t index = 0; index < count; ++index) {
            //a copy, because the list can move
            const auto operand = p_function.operands[first_operand + index];
            p_function.operands.push_back(p_new_registers[get_index(operand)]);
        }

        return new_first_operand;
    }

    void round_copier::add_registers(const instruction &old_instruction) {
        for (size_t result = 0; result < old_instruction.result_count; ++result) {
            const size_t old_register = get_index(old_instruction.result) + result;
            p_new_registers[old_register] = create_number<register_number>(p_function.register_types.size());
            const auto type = p_function.register_types[old_register];
            p_function.register_types.push_back(type);
        }
    }

    instruction round_copier::copy_instruction(const instruction &old_instruction, const block_number next_block) {
        auto new_instruction = old_instruction;
        new_instruction.first_operand = copy_operands(old_instruction.first_operand, old_instruction.operand_count);

        if (old_instruction.result_count > 0) {
            new_instruction.result = p_new_registers[get_index(old_instruction.result)];
        }

        const size_t target_count = get_properties(old_instruction.operation).target_count;

        if (target_count == 0) {
            return new_instruction;
        }

        new_instruction.reference = static_cast<uint32_t>(p_function.targets.size());

        for (size_t index = 0; index < target_count; ++index) {
            auto target = p_function.targets[old_instruction.reference + index];
            target.first_argument = copy_operands(target.first_argument, target.argument_count);
            target.block = target.block == p_first_block ? next_block : p_new_blocks[get_index(target.block)];
            p_function.targets.push_back(target);
        }

        return new_instruction;
    }

    std::vector<register_number> round_copier::add_round(const std::span<const register_number> values, const block_number next_block, const bool has_arguments) {
        const size_t first_new_block = p_function.blocks.size();
        const auto &first_parameters = p_function.blocks[get_index(p_first_block)].parameters;

        for (size_t index = 0; index < first_parameters.size(); ++index) {
            p_new_registers[get_index(first_parameters[index])] = values[index];
        }

        //a target can go to a block that comes later, and a loop inside this one goes back
        for (size_t index = 0; index < p_blocks.size(); ++index) {
            p_new_blocks[get_index(p_blocks[index])] = create_number<block_number>(first_new_block + index);
        }

        std::vector<register_number> next_values;

        for (const auto old_block : p_blocks) {
            const size_t old_index = get_index(old_block);
            bytecode_block new_block;

            if (old_block != p_first_block) {
                for (const auto parameter : p_function.blocks[old_index].parameters) {
                    const auto new_parameter = create_number<register_number>(p_function.register_types.size());
                    const auto type = p_function.register_types[get_index(parameter)];
                    p_function.register_types.push_back(type);
                    p_new_registers[get_index(parameter)] = new_parameter;
                    new_block.parameters.push_back(new_parameter);
                }
            }

            for (const auto &old_instruction : p_function.blocks[old_index].instructions) {
                add_registers(old_instruction);
                new_block.instructions.push_back(copy_instruction(old_instruction, next_block));
            }

            auto &last_instruction = new_block.instructions.back();

            //the first target is the next block of the round
            if (old_block == p_first_block) {
                last_instruction.operation = opcode::jump;
                last_instruction.operand_count = 0;
            }

            for (size_t index = 0; index < get_targets(p_function, last_instruction).size(); ++index) {
                auto &target = p_function.targets[last_instruction.reference + index];

                //no other block goes back to the first one
                if (target.block != next_block) {
                    continue;
                }

                next_values.assign_range(p_function.get_arguments(target));

                if (!has_arguments) {
                    target.argument_count = 0;
                }
            }

            p_function.blocks.push_back(std::move(new_block));
        }

        return next_values;
    }
} // shade
