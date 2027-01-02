//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "loop_swapper.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <utility>
#include <vector>

#include <shared/bytecode/block_targets.hpp>
#include <shared/bytecode/bytecode_block.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/opcode.hpp>

#include "../register_definitions.hpp"
#include "../register_replacements.hpp"
#include "swappable_loops.hpp"

namespace shade {
    namespace {
        class swapped_loops {
            private:
                bytecode_function &p_function;
                const bytecode_loop &p_outer;
                const bytecode_loop &p_inner;
                const counted_loop &p_outer_counted;
                const counted_loop &p_inner_counted;
                const swappable_loops &p_swappable;

                std::vector<instruction> &get_instructions(const block_number block) {
                    return p_function.blocks[get_index(block)].instructions;
                }

                register_number add_register(const bytecode_type type) {
                    p_function.register_types.push_back(type);

                    return create_number<register_number>(p_function.register_types.size() - 1);
                }

                /// Adds an instruction before the last one of the block.
                register_number add_instruction(const block_number block, instruction new_instruction, const bytecode_type result_type, const std::initializer_list<register_number> operands) {
                    new_instruction.result = add_register(result_type);
                    new_instruction.result_count = 1;
                    new_instruction.first_operand = static_cast<uint32_t>(p_function.operands.size());
                    new_instruction.operand_count = static_cast<uint16_t>(operands.size());
                    p_function.operands.append_range(operands);
                    auto &instructions = get_instructions(block);
                    instructions.insert(std::prev(instructions.end()), new_instruction);

                    return new_instruction.result;
                }

                /// Takes the instructions out of the block, except for the last one.
                std::vector<instruction> take_instructions(const block_number block) {
                    auto &instructions = get_instructions(block);
                    const auto last = instructions.back();
                    instructions.pop_back();

                    return std::exchange(instructions, {last});
                }

                /// The constants and addresses go to before both loops. What is calculated from the counter of the outer loop goes to the start of the round, where that counter will be.
                void move_instructions() {
                    std::vector<instruction> first_instructions;
                    std::vector<instruction> round_instructions;

                    for (const auto block : p_outer.blocks) {
                        const bool is_in_round = block != p_inner.first_block && std::ranges::contains(p_inner.blocks, block);

                        for (const auto &instruction : take_instructions(block)) {
                            if (instruction.result_count == 1 && p_swappable.is_invariant(instruction.result)) {
                                first_instructions.push_back(instruction);
                            } else if (is_in_round) {
                                auto &instructions = get_instructions(block);
                                instructions.insert(std::prev(instructions.end()), instruction);
                            } else if (block != p_inner.first_block) {
                                round_instructions.push_back(instruction);
                            }
                        }
                    }

                    auto &entering_instructions = get_instructions(*p_outer.entering_block);
                    entering_instructions.insert(std::prev(entering_instructions.end()), first_instructions.begin(), first_instructions.end());
                    auto &body_instructions = get_instructions(p_inner_counted.body);
                    body_instructions.insert(body_instructions.begin(), round_instructions.begin(), round_instructions.end());
                }

                /// Changes an argument of the jump or branch from one block to another.
                void set_argument(const block_number from, const block_number to, const size_t index, const register_number value) {
                    const auto &last_instruction = get_instructions(from).back();

                    for (size_t target_index = 0; target_index < get_targets(p_function, last_instruction).size(); ++target_index) {
                        auto &target = p_function.targets[last_instruction.reference + target_index];

                        if (target.block != to) {
                            continue;
                        }

                        //another target can have the same arguments
                        const auto first_argument = static_cast<uint32_t>(p_function.operands.size());

                        for (size_t argument = 0; argument < target.argument_count; ++argument) {
                            const auto old_value = p_function.operands[target.first_argument + argument];
                            p_function.operands.push_back(argument == index ? value : old_value);
                        }

                        target.first_argument = first_argument;
                    }
                }

                /// Makes a loop count as the other one did.
                void change_counter(const bytecode_loop &loop, const counted_loop &old_counted, const counted_loop &new_counted, const register_number counter) {
                    const auto returning_block = loop.returning_blocks[0];
                    p_function.blocks[get_index(loop.first_block)].parameters[old_counted.counter_index] = counter;

                    const auto condition = add_instruction(loop.first_block, {.operation = new_counted.is_signed ? opcode::less_signed : opcode::less_unsigned, .type = new_counted.type}, bytecode_type::boolean, {counter, new_counted.limit});
                    auto &branch = get_instructions(loop.first_block).back();
                    branch.first_operand = static_cast<uint32_t>(p_function.operands.size());
                    p_function.operands.push_back(condition);

                    const auto step = add_instruction(returning_block, {.fixed_value = static_cast<uint64_t>(new_counted.step), .operation = opcode::constant, .type = new_counted.type}, new_counted.type, {});
                    const auto next_counter = add_instruction(returning_block, {.operation = opcode::add, .type = new_counted.type}, new_counted.type, {counter, step});
                    set_argument(returning_block, loop.first_block, old_counted.counter_index, next_counter);
                    set_argument(*loop.entering_block, loop.first_block, old_counted.counter_index, new_counted.start);
                }

            public:
                swapped_loops(bytecode_function &function, const loop_structure &loops, const counted_loops &counted, const swappable_loops &swappable, const size_t outer, const size_t inner) : p_function(function), p_outer(loops.get_loops()[outer]), p_inner(loops.get_loops()[inner]), p_outer_counted(*counted.get(outer)), p_inner_counted(*counted.get(inner)), p_swappable(swappable) {
                }

                void swap() {
                    move_instructions();
                    const auto outer_counter = add_register(p_inner_counted.type);
                    const auto inner_counter = add_register(p_outer_counted.type);
                    register_replacements replacements(p_function.register_types.size());
                    replacements.add(p_inner_counted.counter, outer_counter);
                    replacements.add(p_outer_counted.counter, inner_counter);
                    replacements.apply(p_function);
                    change_counter(p_outer, p_outer_counted, p_inner_counted, outer_counter);
                    change_counter(p_inner, p_inner_counted, p_outer_counted, inner_counter);
                }
        };
    }

    bool loop_swapper::run(bytecode_function &function, const loop_structure &loops, const counted_loops &counted) {
        //most functions have no such loops
        std::optional<register_definitions> definitions;

        for (size_t inner = 0; inner < loops.get_loops().size(); ++inner) {
            const auto outer = loops.get_loops()[inner].outer_loop;

            if (!outer || counted.get(inner) == nullptr || counted.get(*outer) == nullptr) {
                continue;
            }

            if (!definitions) {
                definitions.emplace(function);
            }

            swappable_loops swappable(function, loops, counted, *definitions, *outer, inner);

            if (swappable.can_be_swapped()) {
                swapped_loops(function, loops, counted, swappable, *outer, inner).swap();

                return true;
            }
        }

        return false;
    }
} // shade
