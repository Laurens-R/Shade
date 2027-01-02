//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "loop_unroller.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <ranges>
#include <utility>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_size.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/opcode.hpp>
#include <shared/limits.hpp>

#include "../function_rewriter.hpp"
#include "../integer_bits.hpp"
#include "round_copier.hpp"

namespace shade {
    namespace {
        class unrolled_loops {
            private:
                bytecode_function &p_function;
                const loop_structure &p_loops;
                const size_t p_old_block_count;
                size_t p_room;
                /// Whether the block was copied already. Another loop with the same block waits for the next time.
                std::vector<bool> p_is_copied;
                std::vector<bool> p_is_kept;
                /// For each old block the first and last number of the copies that come before it.
                std::vector<std::pair<size_t, size_t>> p_copies;

                /// The instruction for a value of the counter.
                instruction create_counter(const counted_loop &counted, const uint64_t round) {
                    const auto value = static_cast<uint64_t>(*counted.start_value) + round * static_cast<uint64_t>(counted.step);
                    const auto result = create_number<register_number>(p_function.register_types.size());
                    p_function.register_types.push_back(counted.type);

                    return {.fixed_value = limit_to_type(value, counted.type), .result = result, .operation = opcode::constant, .type = counted.type, .result_count = 1};
                }

                void add_rounds(const bytecode_loop &loop, const counted_loop &counted, round_copier &copier, const uint64_t round_count) {
                    const size_t entering_index = get_index(*loop.entering_block);
                    const uint32_t entering_target = p_function.blocks[entering_index].instructions.back().reference;
                    std::vector<register_number> values(std::from_range, p_function.get_arguments(p_function.targets[entering_target]));
                    p_function.targets[entering_target] = {.block = copier.get_new_block(0)};

                    for (uint64_t round = 0; round < round_count; ++round) {
                        const size_t first_new_block = p_function.blocks.size();
                        const auto counter = create_counter(counted, round);
                        const bool is_last = round + 1 == round_count;
                        values[counted.counter_index] = counter.result;
                        //the first block of the loop stays as the one after the last round, so that the other code still finds its values there
                        values = copier.add_round(values, is_last ? loop.first_block : copier.get_new_block(1), is_last);
                        auto &instructions = p_function.blocks[first_new_block].instructions;
                        instructions.insert(instructions.begin(), counter);
                    }
                }

            public:
                unrolled_loops(bytecode_function &function, const loop_structure &loops, const size_t room) : p_function(function), p_loops(loops), p_old_block_count(function.blocks.size()), p_room(room), p_is_copied(function.blocks.size(), false), p_is_kept(function.blocks.size(), true), p_copies(function.blocks.size()) {
                }

                /// The blocks are those of `round_copier::find_blocks`.
                void unroll(const size_t loop_index, const counted_loop &counted, const std::vector<block_number> &blocks) {
                    const auto &loop = p_loops.get_loops()[loop_index];
                    const uint64_t round_count = *counted.get_round_count();
                    const bool has_copied_block = std::ranges::any_of(blocks, [&](const block_number block) {
                        return p_is_copied[get_index(block)];
                    });

                    if (has_copied_block) {
                        return;
                    }

                    round_copier copier(p_function, loop.first_block, blocks);
                    const size_t size = round_count * (copier.get_round_size() + 1);

                    if (size > limits::maximum_unrolled_size || size > p_room) {
                        return;
                    }

                    p_room -= size;
                    const size_t first_copy = p_function.blocks.size();

                    if (round_count > 0) {
                        add_rounds(loop, counted, copier, round_count);
                    }

                    p_copies[get_index(loop.first_block)] = {first_copy, p_function.blocks.size()};

                    for (const auto block : blocks) {
                        p_is_copied[get_index(block)] = true;
                        p_is_kept[get_index(block)] = block == loop.first_block;
                    }

                    auto &last_instruction = p_function.blocks[get_index(loop.first_block)].instructions.back();
                    //the second target is the end of the loop
                    last_instruction.operation = opcode::jump;
                    last_instruction.operand_count = 0;
                    ++last_instruction.reference;
                }

                /// Puts the rounds at the place of their loop. Returns whether there are any changes.
                bool finish() {
                    if (!std::ranges::contains(p_is_copied, true)) {
                        return false;
                    }

                    std::vector<block_number> order;
                    std::vector<block_number> removed_blocks;
                    order.reserve(p_function.blocks.size());

                    for (size_t index = 0; index < p_old_block_count; ++index) {
                        for (size_t copy = p_copies[index].first; copy < p_copies[index].second; ++copy) {
                            order.push_back(create_number<block_number>(copy));
                        }

                        (p_is_kept[index] ? order : removed_blocks).push_back(create_number<block_number>(index));
                    }

                    std::vector<bool> is_kept(p_function.blocks.size(), false);
                    std::fill_n(is_kept.begin(), order.size(), true);
                    order.append_range(removed_blocks);
                    function_rewriter::order_blocks(p_function, order);
                    function_rewriter::keep_blocks(p_function, is_kept);

                    return true;
                }
        };

        bool unroll_once(bytecode_function &function, const loop_structure &loops, const counted_loops &counted, const size_t room) {
            //all of them before the first change, because the structure does not know the new blocks
            std::vector<std::optional<std::vector<block_number>>> blocks(loops.get_loops().size());

            for (size_t loop = 0; loop < blocks.size(); ++loop) {
                if (const auto *const counted_loop = counted.get(loop); counted_loop != nullptr && counted_loop->get_round_count().value_or(limits::maximum_unrolled_rounds + 1) <= limits::maximum_unrolled_rounds) {
                    blocks[loop] = round_copier::find_blocks(function, loops, loop, *counted_loop);
                }
            }

            unrolled_loops unrolled(function, loops, room);

            for (size_t loop = 0; loop < blocks.size(); ++loop) {
                if (blocks[loop]) {
                    unrolled.unroll(loop, *counted.get(loop), *blocks[loop]);
                }
            }

            return unrolled.finish();
        }
    }

    bool loop_unroller::run(bytecode_function &function, const loop_structure &loops, const counted_loops &counted, size_t room) {
        size_t old_size = bytecode_size::get_size(function);

        if (!unroll_once(function, loops, counted, room)) {
            return false;
        }

        //a loop around the ones that are gone can now be a small one itself
        while (loop_structure::can_have_loops(function)) {
            const size_t size = bytecode_size::get_size(function);
            room -= std::min(room, size - std::min(size, old_size));
            old_size = size;
            const loop_structure new_loops(function, 0);
            const counted_loops new_counted(function, new_loops);

            if (!unroll_once(function, new_loops, new_counted, room)) {
                break;
            }
        }

        return true;
    }
} // shade
