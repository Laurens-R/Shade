//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "loop_check_mover.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/instruction_effect.hpp>
#include <shared/bytecode/opcode.hpp>

#include "../instruction_effects.hpp"

namespace shade {
    namespace {
        class moved_checks {
            private:
                bytecode_function &p_function;
                loop_structure &p_loops;
                const size_t p_loop;

                /// The place of the constant in its block. Empty for every other value.
                [[nodiscard]] std::optional<size_t> find_constant(const register_number value) const {
                    const auto &instructions = p_function.blocks[get_index(p_loops.get_block(value))].instructions;
                    const auto position = std::ranges::find(instructions, value, &instruction::result);

                    return position != instructions.end() && position->operation == opcode::constant ? std::optional(static_cast<size_t>(position - instructions.begin())) : std::nullopt;
                }

                /// Whether the value exists before the loop, or is a constant that can be moved as well.
                [[nodiscard]] bool can_use_before(const register_number value) const {
                    return p_loops.is_from_before(p_loop, value) || find_constant(value).has_value();
                }

                void move_constant(const register_number value) {
                    if (p_loops.is_from_before(p_loop, value)) {
                        return;
                    }

                    p_loops.move_before(p_function, p_loop, p_loops.get_block(value), std::array{find_constant(value).value()});
                }

            public:
                moved_checks(bytecode_function &function, loop_structure &loops, const size_t loop) : p_function(function), p_loops(loops), p_loop(loop) {
                }

                /// Moves the checks at the start of the block. Whether nothing else is left that a program can notice.
                bool move_from(const block_number block) {
                    //the check is always the instruction at this index, also after something in front of it has moved
                    size_t index = 0;

                    while (index + 1 < p_function.blocks[get_index(block)].instructions.size()) {
                        const auto checked_instruction = p_function.blocks[get_index(block)].instructions[index];

                        if (only_gives_result(checked_instruction)) {
                            ++index;
                            continue;
                        }

                        const auto operands = p_function.get_operands(checked_instruction);

                        if (get_effect(checked_instruction) != instruction_effect::can_fail || !std::ranges::all_of(operands, [&](const register_number operand) { return can_use_before(operand); })) {
                            return false;
                        }

                        for (const auto operand : operands) {
                            const bool is_in_same_block = p_loops.get_block(operand) == block;
                            move_constant(operand);
                            index -= is_in_same_block && p_loops.get_block(operand) != block ? 1 : 0;
                        }

                        p_loops.move_before(p_function, p_loop, block, std::array{index});
                    }

                    return true;
                }
        };
    }

    void loop_check_mover::run(bytecode_function &function, loop_structure &loops, const counted_loops &counted) {
        for (size_t index = 0; index < loops.get_loops().size(); ++index) {
            const auto &loop = loops.get_loops()[index];

            if (!loop.entering_block) {
                continue;
            }

            moved_checks checks(function, loops, index);

            if (!checks.move_from(loop.first_block)) {
                continue;
            }

            const auto *const counted_loop = counted.get(index);

            if (counted_loop != nullptr && counted_loop->get_round_count().value_or(0) > 0 && loops.get_incoming_count(counted_loop->body) == 1) {
                checks.move_from(counted_loop->body);
            }
        }
    }
} // shade
