//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "function_rewriter.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

#include <shared/bytecode/block_targets.hpp>
#include <shared/bytecode/bytecode_block.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/opcode.hpp>

namespace shade {
    namespace {
        /// The new number of each register, in the order in which they get their values.
        std::vector<register_number> renumber_results(bytecode_function &function) {
            std::vector<register_number> new_numbers(function.register_types.size(), no_register);
            std::vector<bytecode_type> types;
            types.reserve(function.register_types.size());

            const auto add_register = [&](const size_t index) {
                const auto number = create_number<register_number>(types.size());
                new_numbers[index] = number;
                types.push_back(function.register_types[index]);

                return number;
            };

            for (auto &block : function.blocks) {
                for (auto &parameter : block.parameters) {
                    parameter = add_register(get_index(parameter));
                }

                for (auto &instruction : block.instructions) {
                    if (instruction.result_count == 0) {
                        continue;
                    }

                    //several results always have numbers that follow each other
                    const size_t first_index = get_index(instruction.result);
                    instruction.result = add_register(first_index);

                    for (size_t index = 1; index < instruction.result_count; ++index) {
                        add_register(first_index + index);
                    }
                }
            }

            function.register_types = std::move(types);

            return new_numbers;
        }

        void renumber_uses(bytecode_function &function, const std::vector<register_number> &new_numbers) {
            std::vector<register_number> operands;
            std::vector<block_target> targets;
            operands.reserve(function.operands.size());
            targets.reserve(function.targets.size());

            const auto add_operands = [&](const std::span<const register_number> values) {
                const auto first_index = static_cast<uint32_t>(operands.size());

                for (const auto value : values) {
                    operands.push_back(new_numbers[get_index(value)]);
                }

                return first_index;
            };

            for (auto &block : function.blocks) {
                for (auto &instruction : block.instructions) {
                    if (const auto old_targets = get_targets(function, instruction); !old_targets.empty()) {
                        instruction.reference = static_cast<uint32_t>(targets.size());

                        for (const auto &target : old_targets) {
                            const auto first_argument = add_operands(function.get_arguments(target));
                            targets.push_back({.block = target.block, .first_argument = first_argument, .argument_count = target.argument_count});
                        }
                    }

                    instruction.first_operand = add_operands(function.get_operands(instruction));
                }
            }

            function.operands = std::move(operands);
            function.targets = std::move(targets);
        }

        /// Also changes targets that are not used anymore, which makes no difference.
        void change_targets(bytecode_function &function, const std::vector<block_number> &new_numbers) {
            for (auto &target : function.targets) {
                target.block = new_numbers[get_index(target.block)];
            }
        }

        void renumber_slots(bytecode_function &function) {
            if (function.slots.empty()) {
                return;
            }

            std::vector<bool> is_used(function.slots.size(), false);
            std::vector<uint32_t> new_numbers(function.slots.size());
            std::vector<stack_slot> slots;

            const auto for_each_address = [&function](const auto &action) {
                for (auto &block : function.blocks) {
                    for (auto &instruction : block.instructions) {
                        if (instruction.operation == opcode::slot_address) {
                            action(instruction);
                        }
                    }
                }
            };

            for_each_address([&is_used](const instruction &address) {
                is_used[address.reference] = true;
            });

            for (size_t index = 0; index < is_used.size(); ++index) {
                if (is_used[index]) {
                    new_numbers[index] = static_cast<uint32_t>(slots.size());
                    slots.push_back(function.slots[index]);
                }
            }

            for_each_address([&new_numbers](instruction &address) {
                address.reference = new_numbers[address.reference];
            });

            function.slots = std::move(slots);
        }

        void renumber_positions(bytecode_function &function) {
            std::vector<bytecode_position> positions;
            positions.reserve(function.positions.size());

            for (auto &block : function.blocks) {
                for (auto &instruction : block.instructions) {
                    if (instruction.position == no_position) {
                        continue;
                    }

                    const auto &position = function.positions[get_index(instruction.position)];

                    if (positions.empty() || positions.back() != position) {
                        positions.push_back(position);
                    }

                    instruction.position = create_number<position_number>(positions.size() - 1);
                }
            }

            function.positions = std::move(positions);
        }
    }

    void function_rewriter::order_blocks(bytecode_function &function, const std::span<const block_number> order) {
        std::vector<block_number> new_numbers(function.blocks.size());
        std::vector<bytecode_block> blocks;
        blocks.reserve(order.size());

        for (const auto block : order) {
            new_numbers[get_index(block)] = create_number<block_number>(blocks.size());
            blocks.push_back(std::move(function.blocks[get_index(block)]));
        }

        function.blocks = std::move(blocks);
        change_targets(function, new_numbers);
    }

    void function_rewriter::keep_blocks(bytecode_function &function, const std::vector<bool> &is_kept) {
        std::vector<block_number> new_numbers(function.blocks.size());
        std::vector<bytecode_block> blocks;

        for (size_t index = 0; index < function.blocks.size(); ++index) {
            if (is_kept[index]) {
                new_numbers[index] = create_number<block_number>(blocks.size());
                blocks.push_back(std::move(function.blocks[index]));
            }
        }

        function.blocks = std::move(blocks);
        change_targets(function, new_numbers);
    }

    void function_rewriter::renumber(bytecode_function &function) {
        const auto new_numbers = renumber_results(function);
        renumber_uses(function, new_numbers);
        renumber_slots(function);
        renumber_positions(function);
    }
} // shade
