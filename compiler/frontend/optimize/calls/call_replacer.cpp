//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "call_replacer.hpp"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <optional>
#include <ranges>
#include <utility>

#include <shared/bytecode/block_targets.hpp>
#include <shared/bytecode/bytecode_block.hpp>
#include <shared/bytecode/bytecode_size.hpp>
#include <shared/bytecode/opcode.hpp>
#include <shared/limits.hpp>

#include "../function_references.hpp"
#include "../register_replacements.hpp"
#include "../unused/unused_function_remover.hpp"

namespace shade {
    namespace {
        /// Makes the new list of blocks of a function. A block that is divided keeps its parts behind each other, so that the code stays in the order in which it runs.
        class extended_function {
            private:
                bytecode_function &p_function;
                std::vector<bytecode_block> p_blocks;
                /// The new number of the start of each block that the function already had.
                std::vector<block_number> p_new_numbers;
                /// The results of the calls that became another register.
                std::vector<std::pair<register_number, register_number>> p_replaced_results;
                size_t p_old_target_count;

                /// Where the numbers of the copied function start.
                struct first_numbers {
                    uint32_t register_index = 0;
                    uint32_t operand = 0;
                    uint32_t target = 0;
                    uint32_t slot = 0;
                    uint32_t position = 0;
                    uint32_t variable_argument = 0;
                };

                /// Copies everything of the function except its blocks. The arguments are used instead of its parameters.
                first_numbers copy_lists(const bytecode_function &called, const std::vector<register_number> &arguments) {
                    const first_numbers first = {
                        .register_index = static_cast<uint32_t>(p_function.register_types.size()),
                        .operand = static_cast<uint32_t>(p_function.operands.size()),
                        .target = static_cast<uint32_t>(p_function.targets.size()),
                        .slot = static_cast<uint32_t>(p_function.slots.size()),
                        .position = static_cast<uint32_t>(p_function.positions.size()),
                        .variable_argument = static_cast<uint32_t>(p_function.variable_argument_types.size())
                    };

                    p_function.register_types.append_range(called.register_types);
                    p_function.slots.append_range(called.slots);
                    p_function.positions.append_range(called.positions);
                    p_function.variable_argument_types.append_range(called.variable_argument_types);

                    const auto &parameters = called.blocks[0].parameters;
                    std::vector<register_number> new_registers(called.register_types.size());

                    for (size_t index = 0; index < new_registers.size(); ++index) {
                        new_registers[index] = create_number<register_number>(first.register_index + index);
                    }

                    for (size_t index = 0; index < parameters.size(); ++index) {
                        new_registers[get_index(parameters[index])] = arguments[index];
                    }

                    for (const auto operand : called.operands) {
                        p_function.operands.push_back(new_registers[get_index(operand)]);
                    }

                    //the first block of the function continues in the block with the call, and the others come behind it
                    for (const auto &target : called.targets) {
                        p_function.targets.push_back({.block = create_number<block_number>(p_blocks.size() - 1 + get_index(target.block)), .first_argument = first.operand + target.first_argument, .argument_count = target.argument_count});
                    }

                    return first;
                }

                static instruction copy_instruction(instruction copy, const first_numbers &first) {
                    copy.first_operand += first.operand;

                    if (copy.result_count > 0) {
                        copy.result = create_number<register_number>(first.register_index + get_index(copy.result));
                    }

                    if (copy.position != no_position) {
                        copy.position = create_number<position_number>(first.position + get_index(copy.position));
                    }

                    if (get_properties(copy.operation).target_count > 0) {
                        copy.reference += first.target;
                    } else if (copy.operation == opcode::slot_address) {
                        copy.reference += first.slot;
                    } else if (copy.operation == opcode::call_external) {
                        copy.fixed_value += first.variable_argument;
                    }

                    return copy;
                }

                static size_t count_returns(const bytecode_function &called) {
                    return static_cast<size_t>(std::ranges::count_if(called.blocks, [](const bytecode_block &block) {
                        return block.instructions.back().operation == opcode::return_values;
                    }));
                }

                /// Makes the block after the call, with the results as its parameters. Every `return` jumps to it.
                void add_next_block(const instruction &call, const std::vector<size_t> &returning_blocks) {
                    const auto next_block = create_number<block_number>(p_blocks.size());
                    auto &parameters = p_blocks.emplace_back().parameters;

                    for (size_t index = 0; index < call.result_count; ++index) {
                        parameters.push_back(create_number<register_number>(get_index(call.result) + index));
                    }

                    for (const size_t block : returning_blocks) {
                        auto &last_instruction = p_blocks[block].instructions.back();
                        const auto target = static_cast<uint32_t>(p_function.targets.size());
                        p_function.targets.push_back({.block = next_block, .first_argument = last_instruction.first_operand, .argument_count = last_instruction.operand_count});
                        last_instruction = {.reference = target, .operation = opcode::jump};
                    }
                }

            public:
                explicit extended_function(bytecode_function &function) : p_function(function), p_new_numbers(function.blocks.size()), p_old_target_count(function.targets.size()) {
                }

                void start_block(const size_t index) {
                    p_new_numbers[index] = create_number<block_number>(p_blocks.size());
                    p_blocks.push_back({.parameters = std::move(p_function.blocks[index].parameters)});
                }

                void add_instruction(const instruction &instruction) {
                    p_blocks.back().instructions.push_back(instruction);
                }

                void replace_call(const instruction &call, const bytecode_function &called) {
                    const auto operands = p_function.get_operands(call);
                    const auto first = copy_lists(called, {operands.begin(), operands.end()});
                    const bool has_one_return = count_returns(called) == 1;
                    std::vector<size_t> returning_blocks;

                    for (size_t index = 0; index < called.blocks.size(); ++index) {
                        const auto &block = called.blocks[index];

                        if (index > 0) {
                            auto &parameters = p_blocks.emplace_back().parameters;

                            for (const auto parameter : block.parameters) {
                                parameters.push_back(create_number<register_number>(first.register_index + get_index(parameter)));
                            }
                        }

                        for (const auto &instruction : block.instructions) {
                            add_instruction(copy_instruction(instruction, first));
                        }

                        if (block.instructions.back().operation == opcode::return_values) {
                            returning_blocks.push_back(p_blocks.size() - 1);
                        }
                    }

                    //the code after the call can directly follow the last block of the function
                    if (has_one_return && returning_blocks[0] == p_blocks.size() - 1) {
                        const auto results = p_function.get_operands(p_blocks.back().instructions.back());

                        for (size_t index = 0; index < results.size(); ++index) {
                            p_replaced_results.emplace_back(create_number<register_number>(get_index(call.result) + index), results[index]);
                        }

                        p_blocks.back().instructions.pop_back();
                    } else {
                        add_next_block(call, returning_blocks);
                    }
                }

                void finish() {
                    for (size_t index = 0; index < p_old_target_count; ++index) {
                        auto &target = p_function.targets[index];
                        target.block = p_new_numbers[get_index(target.block)];
                    }

                    p_function.blocks = std::move(p_blocks);
                    register_replacements replacements(p_function.register_types.size());

                    for (const auto &[old_result, value] : p_replaced_results) {
                        replacements.add(old_result, value);
                    }

                    replacements.apply(p_function);
                }
        };

        size_t get_slots_size(const bytecode_function &function) {
            size_t size = 0;

            for (const auto &slot : function.slots) {
                size += slot.size;
            }

            return size;
        }

        /// Whether the slots and SIMD registers of the function can be added to a caller that needs this much of the stack already.
        bool fits_on_stack(const bytecode_function &called, const size_t stack_size) {
            const size_t size = bytecode_size::get_stack_size(called);

            return size == 0 || stack_size + size <= limits::maximum_replacing_stack_size;
        }
    }

    call_replacer::call_replacer(bytecode_program &program, const call_order &order) : p_program(program), p_order(order), p_use_counts(program.functions.size(), 0), p_has_macros(std::ranges::any_of(program.functions, &bytecode_function::is_macro)) {
        const auto count_use = [this](const function_number function) {
            ++p_use_counts[get_index(function)];
        };

        for (auto &function : program.functions) {
            for_each_called_function(function, count_use);
        }

        //a function that stays without a call would exist twice if its only call were replaced
        const auto parts = unused_function_remover::find_needed_parts(program);

        for (size_t index = 0; index < p_use_counts.size(); ++index) {
            p_use_counts[index] += parts.has_kept_function(create_number<function_number>(index)) ? 1 : 0;
        }
    }

    bool call_replacer::is_macro_call(const instruction &call) const {
        return p_has_macros && call.operation == opcode::call && p_program.functions[call.reference].is_macro;
    }

    bool call_replacer::can_replace(const instruction &call) const {
        const auto number = create_number<function_number>(call.reference);

        if (call.operation != opcode::call || is_macro_call(call) || p_order.is_in_circle(number) || p_program.share_text_function == number || p_program.release_text_function == number) {
            return false;
        }

        const auto &called = p_program.functions[call.reference];

        if (called.reports_at_caller || get_slots_size(called) > limits::maximum_replacing_slots_size) {
            return false;
        }

        return bytecode_size::get_size(called) <= (p_use_counts[call.reference] == 1 ? limits::maximum_only_call_function_size : limits::maximum_replacing_function_size);
    }

    std::vector<const instruction *> call_replacer::choose_macro_calls(const bytecode_function &function, code_room &room, size_t &stack_size) {
        std::vector<const instruction *> chosen_calls;

        if (!p_has_macros) {
            return chosen_calls;
        }

        size_t slots_room = limits::maximum_macro_slots_size;

        for (const auto &block : function.blocks) {
            for (const auto &call : block.instructions) {
                if (!is_macro_call(call)) {
                    continue;
                }

                const auto &macro = p_program.functions[call.reference];
                const size_t size = bytecode_size::get_size(macro);
                const size_t slots_size = get_slots_size(macro);
                std::optional<remaining_call_reason> reason;

                if (p_order.is_in_circle(create_number<function_number>(call.reference))) {
                    reason = remaining_call_reason::calls_itself;
                } else if (size > room.function) {
                    reason = remaining_call_reason::function_too_large;
                } else if (size > room.program) {
                    reason = remaining_call_reason::program_too_large;
                } else if (slots_size > slots_room) {
                    reason = remaining_call_reason::too_much_stack_for_macros;
                } else if (!fits_on_stack(macro, stack_size)) {
                    reason = remaining_call_reason::too_much_stack_for_function;
                }

                if (reason) {
                    const auto &position = function.positions[get_index(call.position)];

                    //a call that the compiler adds itself, such as in a function for the host, is not in the source
                    if (position.line > 0) {
                        p_remaining_macro_calls.try_emplace({position.file, position.line}, position, macro.name, *reason);
                    }

                    continue;
                }

                room.function -= size;
                room.program -= size;
                slots_room -= slots_size;
                stack_size += bytecode_size::get_stack_size(macro);
                chosen_calls.push_back(&call);
            }
        }

        return chosen_calls;
    }

    std::vector<remaining_macro_call> call_replacer::get_remaining_macro_calls() const {
        return std::ranges::to<std::vector>(p_remaining_macro_calls | std::views::values);
    }

    void call_replacer::run(const function_number caller, code_room room) {
        auto &function = p_program.functions[get_index(caller)];

        //the errors of the code would have the position of the caller of this function
        if (function.reports_at_caller) {
            return;
        }

        size_t stack_size = bytecode_size::get_stack_size(function);
        //before the other functions, so that those do not take the room
        const auto macro_calls = choose_macro_calls(function, room, stack_size);
        const bool has_calls = !macro_calls.empty() || std::ranges::any_of(function.blocks, [this](const bytecode_block &block) {
            return std::ranges::any_of(block.instructions, [this](const instruction &instruction) { return can_replace(instruction); });
        });

        if (!has_calls) {
            return;
        }

        extended_function extended(function);
        size_t slots_room = limits::maximum_replacing_slots_size;
        size_t code_size_room = room.get_smallest();
        auto next_macro_call = macro_calls.begin();

        for (size_t index = 0; index < function.blocks.size(); ++index) {
            extended.start_block(index);

            for (const auto &instruction : function.blocks[index].instructions) {
                const bool is_chosen_macro = next_macro_call != macro_calls.end() && *next_macro_call == &instruction;

                if (!is_chosen_macro && !can_replace(instruction)) {
                    extended.add_instruction(instruction);
                    continue;
                }

                auto &called = p_program.functions[instruction.reference];

                if (is_chosen_macro) {
                    ++next_macro_call;
                } else {
                    const size_t size = bytecode_size::get_size(called);
                    const size_t slots_size = get_slots_size(called);

                    if (size > code_size_room || slots_size > slots_room || !fits_on_stack(called, stack_size)) {
                        extended.add_instruction(instruction);
                        continue;
                    }

                    code_size_room -= size;
                    slots_room -= slots_size;
                    stack_size += bytecode_size::get_stack_size(called);
                }

                extended.replace_call(instruction, called);

                //the function itself still exists, so everything that it calls now has another use
                --p_use_counts[instruction.reference];
                for_each_called_function(called, [this](const function_number number) {
                    ++p_use_counts[get_index(number)];
                });
            }
        }

        extended.finish();
    }
} // shade
