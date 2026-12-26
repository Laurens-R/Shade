//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "block_dominance.hpp"

#include <algorithm>

#include "block_targets.hpp"

namespace shade {
    block_dominance::block_dominance(const bytecode_function &function) : p_tree_places(function.blocks.size()), p_ordered_blocks(find_ordered_blocks(function)), p_predecessors(find_predecessors(function, p_ordered_blocks)), p_immediate_dominators(find_immediate_dominators(p_predecessors)) {
        fill_tree_places();
    }

    std::vector<block_number> block_dominance::find_ordered_blocks(const bytecode_function &function) {
        struct visited_block {
            block_number block{};
            size_t next_target = 0;
        };

        std::vector<block_number> ordered_blocks;
        ordered_blocks.reserve(function.blocks.size());
        std::vector<bool> is_visited(function.blocks.size(), false);
        //a list instead of recursion, because a large function would use too much of the stack
        std::vector<visited_block> path = {{.block = block_number{0}}};
        is_visited[0] = true;

        while (!path.empty()) {
            auto &current = path.back();
            const auto targets = get_targets(function, function.blocks[get_index(current.block)].instructions.back());

            if (current.next_target == targets.size()) {
                ordered_blocks.push_back(current.block);
                path.pop_back();
                continue;
            }

            const auto next_block = targets[current.next_target].block;
            ++current.next_target;

            if (!is_visited[get_index(next_block)]) {
                is_visited[get_index(next_block)] = true;
                path.push_back({.block = next_block});
            }
        }

        std::ranges::reverse(ordered_blocks);

        return ordered_blocks;
    }

    grouped_values block_dominance::find_predecessors(const bytecode_function &function, const std::vector<block_number> &ordered_blocks) {
        std::vector<size_t> order_indexes(function.blocks.size());
        grouped_values predecessors(ordered_blocks.size());

        for (size_t index = 0; index < ordered_blocks.size(); ++index) {
            order_indexes[get_index(ordered_blocks[index])] = index;
        }

        for (size_t index = 0; index < ordered_blocks.size(); ++index) {
            const auto &block = function.blocks[get_index(ordered_blocks[index])];

            for (const auto &target : get_targets(function, block.instructions.back())) {
                predecessors.add(order_indexes[get_index(target.block)], index);
            }
        }

        predecessors.finish();

        return predecessors;
    }

    std::vector<size_t> block_dominance::find_immediate_dominators(const grouped_values &predecessors) {
        std::vector<size_t> dominators(predecessors.get_group_count(), p_no_number);
        dominators[0] = 0;

        const auto find_common_dominator = [&dominators](size_t left, size_t right) {
            while (left != right) {
                //a dominator has a lower index, so the highest one is never the common one
                if (left > right) {
                    left = dominators[left];
                } else {
                    right = dominators[right];
                }
            }

            return left;
        };

        bool has_changed = true;

        while (has_changed) {
            has_changed = false;

            for (size_t index = 1; index < dominators.size(); ++index) {
                size_t dominator = p_no_number;

                for (const size_t predecessor : predecessors.get(index)) {
                    //the end of a loop comes later in the order, so it has no dominator yet the first time
                    if (dominators[predecessor] == p_no_number) {
                        continue;
                    }

                    dominator = dominator == p_no_number ? predecessor : find_common_dominator(dominator, predecessor);
                }

                if (dominators[index] != dominator) {
                    dominators[index] = dominator;
                    has_changed = true;
                }
            }
        }

        return dominators;
    }

    void block_dominance::fill_tree_places() {
        const auto get_place = [&](const size_t index) -> tree_place & {
            return p_tree_places[get_index(p_ordered_blocks[index])];
        };

        //a dominator has a lower index, so the count of a block is complete before it is added to the one above it
        for (size_t index = p_ordered_blocks.size() - 1; index > 0; --index) {
            get_place(p_immediate_dominators[index]).block_count += get_place(index).block_count;
        }

        //for each block, the number for the next one that is placed directly below it
        std::vector<size_t> next_numbers(p_ordered_blocks.size());
        get_place(0).number = 0;
        next_numbers[0] = 1;

        for (size_t index = 1; index < p_ordered_blocks.size(); ++index) {
            auto &place = get_place(index);
            auto &next_number = next_numbers[p_immediate_dominators[index]];

            place.number = next_number;
            next_number += place.block_count;
            next_numbers[index] = place.number + 1;
        }
    }

    std::span<const block_number> block_dominance::get_ordered_blocks() const {
        return p_ordered_blocks;
    }

    std::vector<block_number> block_dominance::get_tree_ordered_blocks() const {
        std::vector<block_number> blocks(p_ordered_blocks.size());

        for (const auto block : p_ordered_blocks) {
            blocks[p_tree_places[get_index(block)].number] = block;
        }

        return blocks;
    }

    std::span<const size_t> block_dominance::get_immediate_dominators() const {
        return p_immediate_dominators;
    }

    std::span<const uint32_t> block_dominance::get_predecessors(const size_t ordered_index) const {
        return p_predecessors.get(ordered_index);
    }

    bool block_dominance::is_reachable(const block_number block) const {
        return p_tree_places[get_index(block)].number != p_no_number;
    }

    bool block_dominance::dominates(const block_number dominator, const block_number block) const {
        if (!is_reachable(dominator) || !is_reachable(block)) {
            return dominator == block;
        }

        const auto &place = p_tree_places[get_index(dominator)];
        const auto number = p_tree_places[get_index(block)].number;

        return number >= place.number && number < place.number + place.block_count;
    }
} // shade
