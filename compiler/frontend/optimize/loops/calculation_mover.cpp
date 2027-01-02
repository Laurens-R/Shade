//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "calculation_mover.hpp"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/instruction_effect.hpp>
#include <shared/bytecode/opcode.hpp>
#include <shared/limits.hpp>

#include "../instruction_effects.hpp"
#include "../joined_comparison.hpp"

namespace shade {
    namespace {
        class moved_calculations {
            private:
                static constexpr size_t p_no_loop = std::numeric_limits<size_t>::max();

                bytecode_function &p_function;
                loop_structure &p_loops;
                /// For each register the last loop for which its instruction could move, and the last one for which it does.
                std::vector<size_t> p_movable_in;
                std::vector<size_t> p_moved_from;

                [[nodiscard]] static bool is_call(const instruction &instruction) {
                    return instruction.operation >= opcode::call && instruction.operation <= opcode::call_runtime;
                }

                [[nodiscard]] bool has_call(const bytecode_loop &loop) const {
                    return std::ranges::any_of(loop.blocks, [&](const block_number block) {
                        return std::ranges::any_of(p_function.blocks[get_index(block)].instructions, is_call);
                    });
                }

                /// Whether the backend uses the value directly in other instructions, so that it takes no time in the loop.
                [[nodiscard]] static bool is_known_in_backend(const instruction &instruction) {
                    switch (instruction.operation) {
                        case opcode::constant:
                            return !is_floating_point(instruction.type);
                        case opcode::slot_address:
                        case opcode::variable_address:
                        case opcode::data_address:
                        case opcode::offset_address:
                            return true;
                        default:
                            return false;
                    }
                }

                [[nodiscard]] bool is_other_than_zero(const register_number value) const {
                    const auto &instructions = p_function.blocks[get_index(p_loops.get_block(value))].instructions;
                    const auto position = std::ranges::find(instructions, value, &instruction::result);

                    return position != instructions.end() && position->operation == opcode::constant && position->fixed_value != 0;
                }

                /// Whether the instruction may run although the loop has no rounds, and is not better where it is.
                [[nodiscard]] bool can_always_run(const instruction &current, const instruction &next_instruction) const {
                    switch (current.operation) {
                        case opcode::divide_signed:
                        case opcode::divide_unsigned:
                        case opcode::remainder_signed:
                        case opcode::remainder_unsigned:
                            //the result of a division by 0 is not defined, and the check in front of it stays in the loop
                            return is_other_than_zero(p_function.get_operands(current)[1]);
                        default:
                            return get_effect(current) == instruction_effect::none && !can_be_joined(p_function, current, next_instruction);
                    }
                }

                /// Also moves what the instruction needs.
                void mark_as_moved(const size_t loop, const instruction &moved_instruction) {
                    std::vector<register_number> open_registers = {moved_instruction.result};

                    while (!open_registers.empty()) {
                        const auto value = open_registers.back();
                        open_registers.pop_back();

                        if (p_loops.is_from_before(loop, value) || p_moved_from[get_index(value)] == loop) {
                            continue;
                        }

                        p_moved_from[get_index(value)] = loop;
                        const auto &instructions = p_function.blocks[get_index(p_loops.get_block(value))].instructions;
                        open_registers.append_range(p_function.get_operands(*std::ranges::find(instructions, value, &instruction::result)));
                    }
                }

                void find_moved(const size_t loop) {
                    size_t count = 0;

                    for (const auto block : p_loops.get_loops()[loop].blocks) {
                        const auto &instructions = p_function.blocks[get_index(block)].instructions;

                        for (size_t index = 0; index + 1 < instructions.size(); ++index) {
                            const auto &current = instructions[index];
                            const bool is_movable = can_always_run(current, instructions[index + 1]) && std::ranges::all_of(p_function.get_operands(current), [&](const register_number operand) {
                                return p_loops.is_from_before(loop, operand) || p_movable_in[get_index(operand)] == loop;
                            });

                            if (!is_movable) {
                                continue;
                            }

                            if (!is_known_in_backend(current)) {
                                if (count == limits::maximum_moved_calculations) {
                                    return;
                                }

                                ++count;
                                mark_as_moved(loop, current);
                            }

                            p_movable_in[get_index(current.result)] = loop;
                        }
                    }
                }

            public:
                moved_calculations(bytecode_function &function, loop_structure &loops) : p_function(function), p_loops(loops), p_movable_in(function.register_types.size(), p_no_loop), p_moved_from(function.register_types.size(), p_no_loop) {
                }

                void move_from(const size_t loop) {
                    const auto &moved_loop = p_loops.get_loops()[loop];

                    if (!moved_loop.entering_block || has_call(moved_loop)) {
                        return;
                    }

                    find_moved(loop);

                    for (const auto block : moved_loop.blocks) {
                        const auto &instructions = p_function.blocks[get_index(block)].instructions;
                        std::vector<size_t> indexes;

                        for (size_t index = 0; index < instructions.size(); ++index) {
                            if (instructions[index].result_count == 1 && p_moved_from[get_index(instructions[index].result)] == loop) {
                                indexes.push_back(index);
                            }
                        }

                        p_loops.move_before(p_function, loop, block, indexes);
                    }
                }
        };
    }

    void calculation_mover::run(bytecode_function &function, loop_structure &loops) {
        moved_calculations calculations(function, loops);

        //an instruction that leaves an inner loop can then leave the one around it as well
        for (size_t loop = 0; loop < loops.get_loops().size(); ++loop) {
            calculations.move_from(loop);
        }
    }
} // shade
