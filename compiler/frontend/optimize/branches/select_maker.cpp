//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "select_maker.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <optional>
#include <ranges>
#include <span>
#include <vector>

#include <shared/bytecode/block_targets.hpp>
#include <shared/bytecode/bytecode_block.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/instruction_effect.hpp>
#include <shared/bytecode/opcode.hpp>
#include <shared/bytecode/reachable_blocks.hpp>
#include <shared/limits.hpp>

#include "../instruction_effects.hpp"
#include "../joined_comparison.hpp"

namespace shade {
    namespace {
        /// Whether the instruction may also run if the program chooses the other side.
        bool can_always_run(const instruction &instruction) {
            switch (instruction.operation) {
                case opcode::divide_signed:
                case opcode::divide_unsigned:
                case opcode::remainder_signed:
                case opcode::remainder_unsigned:
                case opcode::float_divide:
                case opcode::float_remainder:
                    //these take longer than a wrong guess of the processor
                    return false;
                case opcode::select:
                    //only the innermost of choices inside each other is replaced
                    return false;
                default:
                    return get_effect(instruction) == instruction_effect::none;
            }
        }

        class replaced_branches {
            private:
                /// One of the two ways to the block where both come together.
                struct branch_side {
                    /// Where it arrives in that block.
                    block_target end;
                    /// The block in between, if there is one.
                    std::optional<size_t> block;
                };

                using branch_sides = std::array<branch_side, 2>;

                bytecode_function &p_function;
                const reachable_blocks p_reachable;
                std::vector<size_t> p_incoming_counts;
                /// How often each register is used.
                std::vector<size_t> p_use_counts;
                size_t p_room;

                void count_uses(const bytecode_block &block) {
                    for (const auto &instruction : block.instructions) {
                        for (const auto operand : p_function.get_operands(instruction)) {
                            ++p_use_counts[get_index(operand)];
                        }

                        for (const auto &target : get_targets(p_function, instruction)) {
                            ++p_incoming_counts[get_index(target.block)];

                            for (const auto argument : p_function.get_arguments(target)) {
                                ++p_use_counts[get_index(argument)];
                            }
                        }
                    }
                }

                [[nodiscard]] branch_side find_side(const block_target &target) const {
                    const size_t index = get_index(target.block);
                    const auto &[parameters, instructions] = p_function.blocks[index];
                    const bool is_in_between = p_incoming_counts[index] == 1 && parameters.empty() && instructions.back().operation == opcode::jump;

                    if (!is_in_between || !std::ranges::all_of(std::span(instructions).first(instructions.size() - 1), can_always_run)) {
                        return {.end = target, .block = std::nullopt};
                    }

                    return {.end = get_targets(p_function, instructions.back())[0], .block = index};
                }

                /// The number of parameters that get another register from each side. Empty if one of them is a `bool` or SIMD value.
                [[nodiscard]] std::optional<size_t> count_selects(const branch_sides &sides) const {
                    const auto if_true = p_function.get_arguments(sides[0].end);
                    const auto if_false = p_function.get_arguments(sides[1].end);
                    size_t count = 0;

                    for (size_t index = 0; index < if_true.size(); ++index) {
                        if (if_true[index] == if_false[index]) {
                            continue;
                        }

                        const auto type = p_function.register_types[get_index(if_true[index])];

                        //`&&` and `||` have this form too, and `jump_shortener` makes better code of them. A `select` does not accept a SIMD value.
                        if (type == bytecode_type::boolean || is_simd(type)) {
                            return std::nullopt;
                        }

                        ++count;
                    }

                    return count;
                }

                /// How many instructions of the sides need time. Earlier passes leave instructions that nothing uses anymore, such as the address of a slot that is gone.
                [[nodiscard]] size_t count_instructions(const branch_sides &sides) {
                    size_t count = 0;

                    for (const auto &side : sides) {
                        if (!side.block) {
                            continue;
                        }

                        const auto &instructions = p_function.blocks[*side.block].instructions;

                        //from the end, so that everything that uses a result has been visited before it
                        for (const auto &instruction : instructions | std::views::reverse | std::views::drop(1)) {
                            if (p_use_counts[get_index(instruction.result)] == 0) {
                                for (const auto operand : p_function.get_operands(instruction)) {
                                    --p_use_counts[get_index(operand)];
                                }
                            } else if (instruction.operation != opcode::constant) {
                                ++count;
                            }
                        }
                    }

                    return count;
                }

                /// Uses the room for the changes, or gives false if there is not enough.
                bool take_room(const instruction &branch, const branch_sides &sides, const size_t select_count) {
                    //a `select` has three operands
                    const size_t new_size = 4 * select_count + 1 + sides[0].end.argument_count;
                    size_t old_size = 1 + size_t{branch.operand_count};

                    for (const auto &target : get_targets(p_function, branch)) {
                        old_size += target.argument_count;
                    }

                    if (new_size > old_size + p_room) {
                        return false;
                    }

                    p_room = p_room + old_size - new_size;

                    return true;
                }

                /// Moves the instructions of the sides in front of the `branch`. A comparison that only the `branch` uses stays directly before it.
                void move_instructions(std::vector<instruction> &instructions, const branch_sides &sides) {
                    size_t position = instructions.size() - 1;

                    if (position > 0 && can_be_joined(p_function, instructions[position - 1], instructions[position]) && p_use_counts[get_index(instructions[position - 1].result)] == 1) {
                        --position;
                    }

                    for (const auto &side : sides) {
                        if (side.block) {
                            auto &side_instructions = p_function.blocks[*side.block].instructions;
                            const auto jump = std::prev(side_instructions.end());
                            instructions.insert(instructions.begin() + static_cast<ptrdiff_t>(position), side_instructions.begin(), jump);
                            position += side_instructions.size() - 1;
                            side_instructions.erase(side_instructions.begin(), jump);
                        }
                    }
                }

                register_number add_select(std::vector<instruction> &instructions, const register_number condition, const register_number if_true, const register_number if_false) {
                    const auto type = p_function.register_types[get_index(if_true)];
                    const auto result = create_number<register_number>(p_function.register_types.size());
                    const auto first_operand = static_cast<uint32_t>(p_function.operands.size());

                    p_function.register_types.push_back(type);
                    p_function.operands.append_range(std::array{condition, if_true, if_false});
                    instructions.push_back({.result = result, .first_operand = first_operand, .operand_count = 3, .operation = opcode::select, .type = type, .result_count = 1});

                    return result;
                }

                void replace(std::vector<instruction> &instructions, const branch_sides &sides) {
                    move_instructions(instructions, sides);

                    auto last_instruction = instructions.back();
                    const auto condition = p_function.get_operands(last_instruction)[0];
                    std::vector<register_number> arguments;
                    instructions.pop_back();

                    for (size_t index = 0; index < sides[0].end.argument_count; ++index) {
                        //read again for each one, because the list of operands can move
                        const auto if_true = p_function.get_arguments(sides[0].end)[index];
                        const auto if_false = p_function.get_arguments(sides[1].end)[index];
                        arguments.push_back(if_true == if_false ? if_true : add_select(instructions, condition, if_true, if_false));
                    }

                    p_function.targets[last_instruction.reference] = {.block = sides[0].end.block, .first_argument = static_cast<uint32_t>(p_function.operands.size()), .argument_count = static_cast<uint32_t>(arguments.size())};
                    p_function.operands.append_range(arguments);
                    last_instruction.operation = opcode::jump;
                    last_instruction.operand_count = 0;
                    instructions.push_back(last_instruction);
                }

            public:
                replaced_branches(bytecode_function &function, const size_t room) : p_function(function), p_reachable(function), p_incoming_counts(function.blocks.size(), 0), p_use_counts(function.register_types.size(), 0), p_room(room) {
                }

                void run() {
                    for (size_t index = 0; index < p_function.blocks.size(); ++index) {
                        if (p_reachable.contains(create_number<block_number>(index))) {
                            count_uses(p_function.blocks[index]);
                        }
                    }

                    for (size_t index = 0; index < p_function.blocks.size(); ++index) {
                        auto &instructions = p_function.blocks[index].instructions;

                        if (instructions.back().operation != opcode::branch || !p_reachable.contains(create_number<block_number>(index))) {
                            continue;
                        }

                        const auto &branch = instructions.back();
                        const auto targets = get_targets(p_function, branch);
                        const branch_sides sides = {find_side(targets[0]), find_side(targets[1])};

                        if (sides[0].end.block != sides[1].end.block) {
                            continue;
                        }

                        const auto select_count = count_selects(sides);

                        if (select_count && *select_count + count_instructions(sides) <= limits::maximum_select_instruction_count && take_room(branch, sides, *select_count)) {
                            replace(instructions, sides);
                        }
                    }
                }
        };
    }

    void select_maker::run(bytecode_function &function, const size_t room) {
        const bool has_branch = std::ranges::any_of(function.blocks, [](const bytecode_block &block) {
            return block.instructions.back().operation == opcode::branch;
        });

        if (has_branch) {
            replaced_branches(function, room).run();
        }
    }
} // shade
