//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "round_joiner.hpp"

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <ranges>
#include <utility>
#include <vector>

#include <shared/bytecode/block_targets.hpp>
#include <shared/bytecode/bytecode_block.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/opcode.hpp>
#include <shared/limits.hpp>

#include "../function_rewriter.hpp"
#include "../integer_bits.hpp"
#include "round_copier.hpp"

namespace shade {
    namespace {
        /// The most that one loop needs besides its rounds: the conditions before it and the one of the joined rounds, without their arguments.
        constexpr size_t condition_size = 32;

        class joined_rounds {
            private:
                bytecode_function &p_function;
                const loop_structure &p_loops;
                const size_t p_old_block_count;
                size_t p_room;
                /// For each old block the first and last number of the blocks that come before it.
                std::vector<std::pair<size_t, size_t>> p_new_blocks;

                /// Adds an instruction with a result to the block.
                register_number add_instruction(const block_number block, instruction new_instruction, const bytecode_type result_type, const std::initializer_list<register_number> operands) {
                    new_instruction.result = create_number<register_number>(p_function.register_types.size());
                    new_instruction.result_count = 1;
                    new_instruction.first_operand = static_cast<uint32_t>(p_function.operands.size());
                    new_instruction.operand_count = static_cast<uint16_t>(operands.size());
                    p_function.register_types.push_back(result_type);
                    p_function.operands.append_range(operands);
                    p_function.blocks[get_index(block)].instructions.push_back(new_instruction);

                    return new_instruction.result;
                }

                register_number add_constant(const block_number block, const bytecode_type type, const uint64_t value) {
                    return add_instruction(block, {.fixed_value = limit_to_type(value, type), .operation = opcode::constant, .type = type}, type, {});
                }

                register_number add_comparison(const block_number block, const counted_loop &counted, const register_number left, const register_number right) {
                    return add_instruction(block, {.operation = counted.is_signed ? opcode::less_signed : opcode::less_unsigned, .type = counted.type}, bytecode_type::boolean, {left, right});
                }

                /// Adds the values as the arguments of a target. They are copied, because the list can move.
                block_target create_target(const block_number block, const std::vector<register_number> &arguments) {
                    const auto first_argument = static_cast<uint32_t>(p_function.operands.size());
                    p_function.operands.append_range(arguments);

                    return {.block = block, .first_argument = first_argument, .argument_count = static_cast<uint32_t>(arguments.size())};
                }

                void add_branch(const block_number block, const register_number condition, const block_target &if_true, const block_target &if_false) {
                    const auto first_operand = static_cast<uint32_t>(p_function.operands.size());
                    p_function.operands.push_back(condition);
                    p_function.blocks[get_index(block)].instructions.push_back({.first_operand = first_operand, .reference = static_cast<uint32_t>(p_function.targets.size()), .operand_count = 1, .operation = opcode::branch});
                    p_function.targets.push_back(if_true);
                    p_function.targets.push_back(if_false);
                }

                [[nodiscard]] bool can_be_joined(const size_t loop_index, const counted_loop &counted) const {
                    const auto &loop = p_loops.get_loops()[loop_index];
                    const auto round_count = counted.get_round_count();
                    //the distance between the first and the last of these rounds must fit in the type of the counter
                    const auto largest_step = get_largest_signed(counted.type) / static_cast<int64_t>(limits::joined_round_count);

                    if ((round_count && *round_count < limits::joined_round_count) || counted.step > largest_step) {
                        return false;
                    }

                    //must come first: if an inner loop was changed, a block of this one continues with a block that the structure does not know
                    const bool has_inner_loop = std::ranges::any_of(loop.blocks, [&](const block_number block) {
                        return p_loops.find_innermost_loop(block) != loop_index;
                    });

                    if (has_inner_loop) {
                        return false;
                    }

                    return std::ranges::all_of(loop.blocks, [&](const block_number block) {
                        const auto &instructions = p_function.blocks[get_index(block)].instructions;
                        const bool has_call = std::ranges::any_of(instructions, [](const instruction &instruction) {
                            return instruction.operation >= opcode::call && instruction.operation <= opcode::call_runtime;
                        });

                        return !has_call && (block == loop.first_block || std::ranges::all_of(get_targets(p_function, instructions.back()), [&](const block_target &target) {
                            return p_loops.contains(loop_index, target.block);
                        }));
                    });
                }

            public:
                joined_rounds(bytecode_function &function, const loop_structure &loops, const size_t room) : p_function(function), p_loops(loops), p_old_block_count(function.blocks.size()), p_room(room), p_new_blocks(function.blocks.size()) {
                }

                void join(const size_t loop_index, const counted_loop &counted) {
                    const auto &loop = p_loops.get_loops()[loop_index];

                    if (!can_be_joined(loop_index, counted)) {
                        return;
                    }

                    round_copier copier(p_function, loop.first_block, loop.blocks);
                    const size_t round_size = copier.get_round_size();
                    const auto parameters = p_function.blocks[get_index(loop.first_block)].parameters;
                    const size_t size = round_size * limits::joined_round_count + condition_size + 4 * parameters.size();

                    if (round_size > limits::maximum_joined_round_size || size > p_room) {
                        return;
                    }

                    p_room -= size;
                    const auto entering_block = *loop.entering_block;
                    const auto distance = static_cast<uint64_t>(counted.step) * (limits::joined_round_count - 1);
                    const auto first_new_block = create_number<block_number>(p_function.blocks.size());
                    const auto old_jump = p_function.blocks[get_index(entering_block)].instructions.back();
                    const std::vector<register_number> start_values(std::from_range, p_function.get_arguments(p_function.targets[old_jump.reference]));
                    p_function.blocks[get_index(entering_block)].instructions.pop_back();

                    //with both known there are enough rounds, and otherwise the second block only comes after the first comparison is true
                    const bool is_known = counted.get_round_count().has_value();
                    const auto distance_block = is_known ? entering_block : first_new_block;
                    const auto condition_block = create_number<block_number>(get_index(first_new_block) + (is_known ? 0 : 1));
                    const auto limit = counted.limit_value ? add_constant(entering_block, counted.type, static_cast<uint64_t>(*counted.limit_value)) : counted.limit;

                    if (!is_known) {
                        add_branch(entering_block, add_comparison(entering_block, counted, counted.start, limit), {.block = distance_block}, create_target(loop.first_block, start_values));
                        p_function.blocks.emplace_back();
                    }

                    const auto distance_register = add_constant(distance_block, counted.type, distance);
                    const auto last_limit = add_instruction(distance_block, {.operation = opcode::subtract, .type = counted.type}, counted.type, {limit, distance_register});

                    if (is_known) {
                        p_function.blocks[get_index(entering_block)].instructions.push_back({.reference = static_cast<uint32_t>(p_function.targets.size()), .operation = opcode::jump});
                        p_function.targets.push_back(create_target(condition_block, start_values));
                    } else {
                        const auto complete_distance = add_instruction(distance_block, {.operation = opcode::subtract, .type = counted.type}, counted.type, {limit, counted.start});
                        const auto has_enough_rounds = add_instruction(distance_block, {.operation = opcode::less_unsigned, .type = counted.type}, bytecode_type::boolean, {distance_register, complete_distance});
                        add_branch(distance_block, has_enough_rounds, create_target(condition_block, start_values), create_target(loop.first_block, start_values));
                    }

                    add_rounds(loop, counted, copier, last_limit);
                    p_new_blocks[get_index(loop.first_block)] = {get_index(first_new_block), p_function.blocks.size()};
                }

                void add_rounds(const bytecode_loop &loop, const counted_loop &counted, round_copier &copier, const register_number last_limit) {
                    const auto condition_block = create_number<block_number>(p_function.blocks.size());
                    std::vector<register_number> values;
                    bytecode_block new_block;

                    for (const auto parameter : p_function.blocks[get_index(loop.first_block)].parameters) {
                        values.push_back(create_number<register_number>(p_function.register_types.size()));
                        const auto type = p_function.register_types[get_index(parameter)];
                        p_function.register_types.push_back(type);
                    }

                    new_block.parameters = values;
                    p_function.blocks.push_back(std::move(new_block));
                    add_branch(condition_block, add_comparison(condition_block, counted, values[counted.counter_index], last_limit), {.block = copier.get_new_block(0)}, create_target(loop.first_block, values));

                    for (size_t round = 0; round < limits::joined_round_count; ++round) {
                        const bool is_last = round + 1 == limits::joined_round_count;
                        values = copier.add_round(values, is_last ? condition_block : copier.get_new_block(1), is_last);
                    }
                }

                /// Puts the joined rounds before the loop that they belong to. Returns whether there are any changes.
                bool finish() {
                    if (p_function.blocks.size() == p_old_block_count) {
                        return false;
                    }

                    std::vector<block_number> order;
                    order.reserve(p_function.blocks.size());

                    for (size_t index = 0; index < p_old_block_count; ++index) {
                        for (size_t block = p_new_blocks[index].first; block < p_new_blocks[index].second; ++block) {
                            order.push_back(create_number<block_number>(block));
                        }

                        order.push_back(create_number<block_number>(index));
                    }

                    function_rewriter::order_blocks(p_function, order);

                    return true;
                }
        };
    }

    bool round_joiner::run(bytecode_function &function, const loop_structure &loops, const counted_loops &counted, const size_t room) {
        joined_rounds rounds(function, loops, room);

        for (size_t loop = 0; loop < loops.get_loops().size(); ++loop) {
            if (const auto *const counted_loop = counted.get(loop)) {
                rounds.join(loop, *counted_loop);
            }
        }

        return rounds.finish();
    }
} // shade
