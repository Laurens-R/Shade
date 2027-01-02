//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "swappable_loops.hpp"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <optional>
#include <ranges>
#include <span>

#include <shared/bytecode/block_targets.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instruction_effect.hpp>
#include <shared/bytecode/opcode.hpp>

#include "../instruction_effects.hpp"

namespace shade {
    namespace {
        /// Whether it can run although the loop has no rounds.
        bool can_run_before(const instruction &instruction) {
            switch (instruction.operation) {
                case opcode::divide_signed:
                case opcode::divide_unsigned:
                case opcode::remainder_signed:
                case opcode::remainder_unsigned:
                    return false;
                default:
                    return get_effect(instruction) == instruction_effect::none && instruction.result_count == 1;
            }
        }
    }

    swappable_loops::swappable_loops(const bytecode_function &function, const loop_structure &loops, const counted_loops &counted, const register_definitions &definitions, const size_t outer, const size_t inner) : p_function(function), p_loops(loops), p_outer(outer), p_inner(inner), p_outer_counted(*counted.get(outer)), p_inner_counted(*counted.get(inner)), p_definitions(definitions), p_places(function, definitions), p_ranges(function, loops, counted, definitions), p_steps(function, loops, counted, definitions) {
    }

    const bytecode_block &swappable_loops::get_block(const block_number block) const {
        return p_function.blocks[get_index(block)];
    }

    std::vector<block_target> swappable_loops::get_targets_of(const block_number block) const {
        return {std::from_range, get_targets(p_function, get_block(block).instructions.back())};
    }

    std::vector<register_number> swappable_loops::get_first_values(const size_t loop) const {
        return {std::from_range, p_function.get_arguments(get_targets_of(*p_loops.get_loops()[loop].entering_block)[0])};
    }

    std::vector<register_number> swappable_loops::get_next_values(const size_t loop) const {
        const auto targets = get_targets_of(p_loops.get_loops()[loop].returning_blocks[0]);

        return {std::from_range, p_function.get_arguments(*std::ranges::find(targets, p_loops.get_loops()[loop].first_block, &block_target::block))};
    }

    void swappable_loops::find_invariants() {
        p_is_invariant.assign(p_function.register_types.size(), false);

        for (size_t index = 0; index < p_is_invariant.size(); ++index) {
            p_is_invariant[index] = p_loops.is_from_before(p_outer, create_number<register_number>(index));
        }

        for (const auto block : p_loops.get_loops()[p_outer].blocks) {
            for (const auto &instruction : get_block(block).instructions) {
                if (can_run_before(instruction) && std::ranges::all_of(p_function.get_operands(instruction), [&](const register_number operand) { return is_invariant(operand); })) {
                    p_is_invariant[get_index(instruction.result)] = true;
                }
            }
        }
    }

    bool swappable_loops::is_invariant(const register_number value) const {
        return p_is_invariant[get_index(value)];
    }

    bool swappable_loops::has_simple_blocks() const {
        const auto &outer = p_loops.get_loops()[p_outer];
        const auto &inner = p_loops.get_loops()[p_inner];

        if (p_loops.get_incoming_count(p_inner_counted.body) != 1 || p_inner_counted.body == inner.first_block || p_outer_counted.body == outer.first_block) {
            return false;
        }

        return std::ranges::all_of(outer.blocks, [&](const block_number block) {
            const auto loop = p_loops.find_innermost_loop(block);
            const auto targets = get_targets_of(block);

            if (loop != p_outer && loop != p_inner) {
                return false;
            }

            if (block == outer.first_block || block == inner.first_block) {
                return std::ranges::all_of(targets, [](const block_target &target) { return target.argument_count == 0; });
            }

            if (loop == p_outer) {
                return get_block(block).parameters.empty() && targets.size() == 1;
            }

            return std::ranges::all_of(targets, [&](const block_target &target) { return p_loops.contains(p_inner, target.block); });
        });
    }

    bool swappable_loops::has_simple_instructions() const {
        const auto &inner = p_loops.get_loops()[p_inner];

        for (const auto block : p_loops.get_loops()[p_outer].blocks) {
            const bool is_in_round = block != inner.first_block && p_loops.find_innermost_loop(block) == p_inner;
            const auto instructions = std::span(get_block(block).instructions);

            for (const auto &instruction : instructions.first(instructions.size() - 1)) {
                const bool is_memory_access = instruction.operation == opcode::load || instruction.operation == opcode::store;

                if (get_effect(instruction) != instruction_effect::none && !(is_in_round && is_memory_access)) {
                    return false;
                }

                //the first block of the inner loop only gets a new comparison
                if (block == inner.first_block && !is_invariant(instruction.result) && instruction.result != p_function.get_operands(instructions.back())[0]) {
                    return false;
                }
            }
        }

        return is_invariant(p_inner_counted.start) && is_invariant(p_inner_counted.limit) && is_invariant(p_outer_counted.limit);
    }

    bool swappable_loops::has_no_later_uses() const {
        const auto &outer_parameters = get_block(p_loops.get_loops()[p_outer].first_block).parameters;
        const auto &inner_parameters = get_block(p_loops.get_loops()[p_inner].first_block).parameters;

        for (size_t index = 0; index < p_function.blocks.size(); ++index) {
            const auto block = create_number<block_number>(index);
            const bool is_in_outer = p_loops.contains(p_outer, block);

            if (p_loops.contains(p_inner, block)) {
                continue;
            }

            const auto is_allowed = [&](const register_number value) {
                if (is_invariant(value)) {
                    return true;
                }

                if (value == p_inner_counted.counter || (!is_in_outer && value == p_outer_counted.counter)) {
                    return false;
                }

                if (!p_loops.is_from_before(p_inner, value)) {
                    return is_in_outer && std::ranges::contains(inner_parameters, value);
                }

                return is_in_outer || std::ranges::contains(outer_parameters, value);
            };

            for (const auto &instruction : p_function.blocks[index].instructions) {
                if (!std::ranges::all_of(p_function.get_operands(instruction), is_allowed)) {
                    return false;
                }

                for (const auto &target : get_targets(p_function, instruction)) {
                    if (!std::ranges::all_of(p_function.get_arguments(target), is_allowed)) {
                        return false;
                    }
                }
            }
        }

        return true;
    }

    bool swappable_loops::is_sum(const register_number sum, const register_number next_value) const {
        const auto *const definition = p_definitions.get(next_value);

        if (definition == nullptr || p_loops.is_from_before(p_inner, next_value) || p_use_counts[get_index(next_value)] != 1 || !std::ranges::contains(p_function.get_operands(*definition), sum)) {
            return false;
        }

        switch (definition->operation) {
            case opcode::add:
            case opcode::multiply:
            case opcode::bitwise_and:
            case opcode::bitwise_or:
            case opcode::bitwise_xor:
                return true;
            default:
                return false;
        }
    }

    bool swappable_loops::has_only_sums() const {
        const auto &outer_parameters = get_block(p_loops.get_loops()[p_outer].first_block).parameters;
        const auto &inner_parameters = get_block(p_loops.get_loops()[p_inner].first_block).parameters;
        const auto first_values = get_first_values(p_inner);
        const auto next_outer_values = get_next_values(p_outer);
        const auto next_inner_values = get_next_values(p_inner);

        if (outer_parameters.size() != inner_parameters.size()) {
            return false;
        }

        for (size_t index = 0; index < inner_parameters.size(); ++index) {
            if (index == p_inner_counted.counter_index) {
                continue;
            }

            const auto outer_parameter = std::ranges::find(outer_parameters, first_values[index]);

            if (outer_parameter == outer_parameters.end() || *outer_parameter == p_outer_counted.counter || next_outer_values[static_cast<size_t>(outer_parameter - outer_parameters.begin())] != inner_parameters[index]) {
                return false;
            }

            const auto use_count_in_outer = [&] {
                size_t count = 0;

                for (const auto block : p_loops.get_loops()[p_outer].blocks) {
                    for (const auto &instruction : get_block(block).instructions) {
                        count += static_cast<size_t>(std::ranges::count(p_function.get_operands(instruction), *outer_parameter));

                        for (const auto &target : get_targets(p_function, instruction)) {
                            count += static_cast<size_t>(std::ranges::count(p_function.get_arguments(target), *outer_parameter));
                        }
                    }
                }

                return count;
            }();

            //once in the calculation and once as the value for the next round of the outer loop
            if (use_count_in_outer != 1 || p_use_counts[get_index(inner_parameters[index])] != 2 || !is_sum(inner_parameters[index], next_inner_values[index])) {
                return false;
            }
        }

        return true;
    }

    bool swappable_loops::has_own_place_in_each_round(const instruction &store, const block_number block) const {
        struct index_step {
            const counted_loop *loop = nullptr;
            uint64_t step = 0;
            /// Between the first and the last round.
            uint64_t distance = 0;
        };

        std::vector<index_step> steps;
        auto address = p_function.get_operands(store)[0];

        while (!is_invariant(address)) {
            const auto *const definition = p_definitions.get(address);

            if (definition == nullptr || (definition->operation != opcode::offset_address && definition->operation != opcode::element_address)) {
                return false;
            }

            const auto operands = p_function.get_operands(*definition);
            address = operands[0];

            if (definition->operation == opcode::offset_address || is_invariant(operands[1])) {
                continue;
            }

            const auto range = p_ranges.find_range(operands[1], block);
            //much larger than any array, so that the calculations below fit
            constexpr uint64_t largest_value = std::numeric_limits<uint32_t>::max() / 2;

            if (!range || definition->fixed_value > largest_value || static_cast<uint64_t>(range->loop->step) > largest_value) {
                return false;
            }

            const auto distance = static_cast<uint64_t>(range->largest) - static_cast<uint64_t>(range->smallest);

            if (distance > largest_value) {
                return false;
            }

            steps.push_back({.loop = range->loop, .step = definition->fixed_value * static_cast<uint64_t>(range->loop->step), .distance = definition->fixed_value * distance});
        }

        if (steps.size() != 2 || steps[0].loop == steps[1].loop) {
            return false;
        }

        std::ranges::sort(steps, {}, &index_step::step);
        const size_t size = get_size(store.type);

        return steps[0].step >= size && steps[1].step >= steps[0].distance + size;
    }

    bool swappable_loops::has_independent_memory() const {
        struct memory_access {
            const instruction *access = nullptr;
            memory_place place;
            block_number block{};
        };

        std::vector<memory_access> reads;
        std::vector<memory_access> writes;

        for (const auto block : p_loops.get_loops()[p_inner].blocks) {
            for (const auto &instruction : get_block(block).instructions) {
                if (instruction.operation == opcode::load) {
                    reads.push_back({.access = &instruction, .place = p_places.get_read_place(instruction), .block = block});
                } else if (instruction.operation == opcode::store) {
                    writes.push_back({.access = &instruction, .place = p_places.get_written_place(instruction), .block = block});
                }
            }
        }

        const auto is_independent = [&](const memory_access &write, const memory_access &other) {
            const bool is_same_element = write.place.address == other.place.address && write.access->fixed_value == other.access->fixed_value && write.access->type == other.access->type;

            return is_same_element || p_places.are_separate(write.place.base, other.place.base);
        };

        return std::ranges::all_of(writes, [&](const memory_access &write) {
            return has_own_place_in_each_round(*write.access, write.block)
                && std::ranges::all_of(reads, [&](const memory_access &read) { return is_independent(write, read); })
                && std::ranges::all_of(writes, [&](const memory_access &other) { return is_independent(write, other); });
        });
    }

    bool swappable_loops::has_smaller_steps() const {
        bool has_memory_access = false;

        for (const auto block : p_loops.get_loops()[p_inner].blocks) {
            for (const auto &instruction : get_block(block).instructions) {
                if (instruction.operation != opcode::load && instruction.operation != opcode::store) {
                    continue;
                }

                const auto address = p_function.get_operands(instruction)[0];
                const auto inner_step = p_steps.get_step(address, p_inner);
                const auto outer_step = p_steps.get_step(address, p_outer);

                if (!inner_step || !outer_step || std::abs(*inner_step) <= std::abs(*outer_step)) {
                    return false;
                }

                has_memory_access = true;
            }
        }

        return has_memory_access;
    }

    bool swappable_loops::can_be_swapped() {
        //the cheapest ones first, because most loops stay
        if (!has_simple_blocks() || !has_smaller_steps()) {
            return false;
        }

        find_invariants();

        if (!has_simple_instructions() || !has_no_later_uses()) {
            return false;
        }

        p_use_counts.assign(p_function.register_types.size(), 0);

        for (const auto &block : p_function.blocks) {
            for (const auto &instruction : block.instructions) {
                for (const auto operand : p_function.get_operands(instruction)) {
                    ++p_use_counts[get_index(operand)];
                }

                for (const auto &target : get_targets(p_function, instruction)) {
                    for (const auto argument : p_function.get_arguments(target)) {
                        ++p_use_counts[get_index(argument)];
                    }
                }
            }
        }

        return has_only_sums() && has_independent_memory();
    }
} // shade
