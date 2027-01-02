//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "index_ranges.hpp"

#include <vector>

#include <shared/bytecode/opcode.hpp>

#include "../integer_bits.hpp"

namespace shade {
    index_ranges::index_ranges(const bytecode_function &function, const loop_structure &loops, const counted_loops &counted, const register_definitions &definitions) : p_function(function), p_loops(loops), p_counted(counted), p_definitions(definitions) {
    }

    std::optional<uint64_t> index_ranges::find_constant(const register_number value) const {
        const auto *const definition = p_definitions.get(value);

        return definition != nullptr && definition->operation == opcode::constant ? std::optional(definition->fixed_value) : std::nullopt;
    }

    const counted_loop *index_ranges::find_loop(const register_number counter, const block_number block) const {
        const auto *const loop = p_counted.find_by_counter(p_loops, counter);

        return loop != nullptr && p_loops.get_incoming_count(loop->body) == 1 && p_loops.get_dominance().dominates(loop->body, block) ? loop : nullptr;
    }

    std::optional<std::pair<register_number, int64_t>> index_ranges::find_distance(const instruction &instruction) const {
        const auto operands = p_function.get_operands(instruction);

        if (const auto constant = find_constant(operands[1])) {
            const auto distance = read_signed(*constant, instruction.type);

            if (instruction.operation == opcode::add) {
                return std::pair(operands[0], distance);
            }

            //the smallest number has no positive one
            return distance == get_smallest_signed(instruction.type) ? std::nullopt : std::optional(std::pair(operands[0], -distance));
        }

        if (const auto constant = find_constant(operands[0]); constant && instruction.operation == opcode::add) {
            return std::pair(operands[1], read_signed(*constant, instruction.type));
        }

        return std::nullopt;
    }

    std::optional<index_range> index_ranges::find_range(const register_number value, const block_number block) const {
        std::vector<const instruction *> changes;
        auto current = value;
        const counted_loop *loop = find_loop(current, block);

        while (loop == nullptr) {
            const auto *const definition = p_definitions.get(current);

            if (definition == nullptr) {
                return std::nullopt;
            }

            switch (definition->operation) {
                case opcode::extend_signed:
                case opcode::extend_unsigned:
                    current = p_function.get_operands(*definition)[0];
                    break;
                case opcode::add:
                case opcode::subtract: {
                    const auto distance = find_distance(*definition);

                    if (!distance) {
                        return std::nullopt;
                    }

                    current = distance->first;
                    break;
                }
                default:
                    return std::nullopt;
            }

            changes.push_back(definition);
            loop = find_loop(current, block);
        }

        if (loop->get_round_count().value_or(0) == 0 || *loop->limit_value - 1 > get_largest_signed(loop->type)) {
            return std::nullopt;
        }

        index_range range = {.smallest = *loop->start_value, .largest = *loop->limit_value - 1, .loop = loop};

        while (!changes.empty()) {
            const auto &change = *changes.back();
            changes.pop_back();

            if (change.operation == opcode::extend_signed) {
                continue;
            }

            if (change.operation == opcode::extend_unsigned) {
                if (range.smallest < 0) {
                    return std::nullopt;
                }

                continue;
            }

            const int64_t distance = find_distance(change)->second;
            const auto smallest_allowed = get_smallest_signed(change.type);
            const auto largest_allowed = get_largest_signed(change.type);

            if (distance < 0 ? range.smallest < smallest_allowed - distance : range.largest > largest_allowed - distance) {
                return std::nullopt;
            }

            range.smallest += distance;
            range.largest += distance;
        }

        return range;
    }
} // shade
