//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "jump_shortener.hpp"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <optional>
#include <span>
#include <vector>

#include <shared/bytecode/block_targets.hpp>
#include <shared/bytecode/bytecode_block.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/opcode.hpp>

namespace shade {
    namespace {
        class shortened_targets {
            private:
                bytecode_function &p_function;
                /// For each register the value, if it is a constant bool.
                std::vector<std::optional<bool>> p_constants;
                /// For each block that can be skipped, the index of the parameter that it does a branch on.
                std::vector<std::optional<size_t>> p_conditions;
                std::vector<bool> p_is_skipped;
                size_t p_room;

                void find_constants() {
                    for (const auto &block : p_function.blocks) {
                        for (const auto &instruction : block.instructions) {
                            if (instruction.operation == opcode::constant && instruction.type == bytecode_type::boolean) {
                                p_constants[get_index(instruction.result)] = instruction.fixed_value != 0;
                            }
                        }
                    }
                }

                /// The index of the parameter that decides where the block continues, if it does nothing else than that.
                [[nodiscard]] std::optional<size_t> find_condition(const bytecode_block &block) const {
                    const auto &last_instruction = block.instructions.back();

                    if (last_instruction.operation != opcode::branch || block.parameters.empty()) {
                        return std::nullopt;
                    }

                    const bool has_only_constants = std::ranges::all_of(std::span(block.instructions).first(block.instructions.size() - 1), [](const instruction &instruction) {
                        return instruction.operation == opcode::constant;
                    });

                    const auto parameter = std::ranges::find(block.parameters, p_function.get_operands(last_instruction)[0]);

                    if (!has_only_constants || parameter == block.parameters.end()) {
                        return std::nullopt;
                    }

                    return static_cast<size_t>(parameter - block.parameters.begin());
                }

                /// Another block can also use the parameters of a block. These would not have a value anymore on the shorter path, so that block is not skipped.
                void keep_blocks_with_used_parameters() {
                    //the first block has the parameters of the function, and no target refers to it
                    constexpr size_t no_block = 0;
                    std::vector<size_t> parameter_blocks(p_function.register_types.size(), no_block);

                    for (size_t index = 1; index < p_function.blocks.size(); ++index) {
                        if (p_conditions[index]) {
                            for (const auto parameter : p_function.blocks[index].parameters) {
                                parameter_blocks[get_index(parameter)] = index;
                            }
                        }
                    }

                    for (size_t index = 0; index < p_function.blocks.size(); ++index) {
                        const auto check_use = [&](const register_number value) {
                            if (const size_t block = parameter_blocks[get_index(value)]; block != no_block && block != index) {
                                p_conditions[block].reset();
                            }
                        };

                        for (const auto &instruction : p_function.blocks[index].instructions) {
                            std::ranges::for_each(p_function.get_operands(instruction), check_use);

                            for (const auto &target : get_targets(p_function, instruction)) {
                                std::ranges::for_each(p_function.get_arguments(target), check_use);
                            }
                        }
                    }
                }

                /// The target that the block of this one would continue with, with the arguments that it would pass. Empty if that is not known.
                std::optional<block_target> find_next_target(const block_target &target) {
                    const size_t index = get_index(target.block);

                    if (!p_conditions[index]) {
                        return std::nullopt;
                    }

                    const auto condition = p_constants[get_index(p_function.get_arguments(target)[*p_conditions[index]])];

                    if (!condition) {
                        return std::nullopt;
                    }

                    const auto &[parameters, instructions] = p_function.blocks[index];
                    auto next_target = get_targets(p_function, instructions.back())[*condition ? 0 : 1];

                    if (next_target.argument_count > p_room) {
                        return std::nullopt;
                    }

                    p_room -= next_target.argument_count;
                    p_is_skipped[index] = true;
                    const auto first_argument = static_cast<uint32_t>(p_function.operands.size());

                    for (size_t argument_index = 0; argument_index < next_target.argument_count; ++argument_index) {
                        const auto argument = p_function.get_arguments(next_target)[argument_index];
                        const auto parameter = std::ranges::find(parameters, argument);
                        //a copy, because the list can move
                        const auto value = parameter == parameters.end() ? argument : p_function.get_arguments(target)[static_cast<size_t>(parameter - parameters.begin())];
                        p_function.operands.push_back(value);
                    }

                    next_target.first_argument = first_argument;

                    return next_target;
                }

                void shorten(block_target &target) {
                    //a loop without an end can consist of only such blocks
                    for (size_t step = 0; step < p_function.blocks.size(); ++step) {
                        const auto next_target = find_next_target(target);

                        if (!next_target) {
                            return;
                        }

                        target = *next_target;
                    }
                }

                /// The shorter path can use the constants of a skipped block, so these go to the start of the function. That costs nothing, because the backend uses the value directly.
                void move_constants() {
                    std::vector<instruction> constants;

                    for (size_t index = 0; index < p_function.blocks.size(); ++index) {
                        if (p_is_skipped[index]) {
                            auto &instructions = p_function.blocks[index].instructions;
                            const auto last = std::prev(instructions.end());
                            constants.insert(constants.end(), instructions.begin(), last);
                            instructions.erase(instructions.begin(), last);
                        }
                    }

                    auto &first_instructions = p_function.blocks[0].instructions;
                    first_instructions.insert(first_instructions.begin(), constants.begin(), constants.end());
                }

            public:
                shortened_targets(bytecode_function &function, const size_t room) : p_function(function), p_constants(function.register_types.size()), p_conditions(function.blocks.size()), p_is_skipped(function.blocks.size(), false), p_room(room) {
                }

                void run() {
                    bool can_skip = false;

                    for (size_t index = 1; index < p_function.blocks.size(); ++index) {
                        p_conditions[index] = find_condition(p_function.blocks[index]);
                        can_skip = can_skip || p_conditions[index];
                    }

                    if (!can_skip) {
                        return;
                    }

                    find_constants();
                    keep_blocks_with_used_parameters();

                    for (const auto &block : p_function.blocks) {
                        const auto &last_instruction = block.instructions.back();
                        const size_t target_count = get_targets(p_function, last_instruction).size();

                        for (size_t index = 0; index < target_count; ++index) {
                            shorten(p_function.targets[last_instruction.reference + index]);
                        }
                    }

                    move_constants();
                }
        };
    }

    void jump_shortener::run(bytecode_function &function, const size_t room) {
        //every change needs a second block
        if (function.blocks.size() == 1) {
            return;
        }

        shortened_targets(function, room).run();
    }
} // shade
