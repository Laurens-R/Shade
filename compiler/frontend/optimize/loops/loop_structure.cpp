//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "loop_structure.hpp"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <utility>

#include <shared/bytecode/block_targets.hpp>
#include <shared/bytecode/bytecode_block.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/opcode.hpp>

#include "../branches/incoming_targets.hpp"
#include "../function_rewriter.hpp"

namespace shade {
    loop_structure::loop_structure(bytecode_function &function, const size_t room) {
        find_loops(function);

        if (add_entering_blocks(function, room)) {
            find_loops(function);
        }

        p_incoming_counts = count_incoming_targets(function);
        find_register_blocks(function);
    }

    bool loop_structure::can_have_loops(const bytecode_function &function) {
        for (size_t index = 0; index < function.blocks.size(); ++index) {
            //every circle has a target that does not go forward
            for (const auto &target : get_targets(function, function.blocks[index].instructions.back())) {
                if (get_index(target.block) <= index) {
                    return true;
                }
            }
        }

        return false;
    }

    void loop_structure::find_loops(const bytecode_function &function) {
        p_dominance.emplace(function);
        p_loops.clear();
        p_innermost_loops.assign(function.blocks.size(), p_no_loop);

        const size_t block_count = p_dominance->get_ordered_blocks().size();
        //for each of the ordered blocks the last loop for which it was visited
        std::vector<size_t> visited_loops(block_count, p_no_loop);

        //the first block of an inner loop comes after that of the loop around it
        for (size_t index = block_count; index > 0; --index) {
            add_loop(function, index - 1, visited_loops);
        }
    }

    void loop_structure::add_loop(const bytecode_function &function, const size_t ordered_index, std::vector<size_t> &visited_loops) {
        const auto ordered_blocks = p_dominance->get_ordered_blocks();
        const auto first_block = ordered_blocks[ordered_index];
        bytecode_loop loop{.first_block = first_block};
        std::vector<size_t> open_blocks;
        size_t entering_count = 0;

        for (const size_t predecessor : p_dominance->get_predecessors(ordered_index)) {
            const auto block = ordered_blocks[predecessor];

            if (!p_dominance->dominates(first_block, block)) {
                loop.entering_block = block;
                ++entering_count;
            } else if (!std::ranges::contains(loop.returning_blocks, block)) {
                loop.returning_blocks.push_back(block);
                open_blocks.push_back(predecessor);
            }
        }

        if (open_blocks.empty()) {
            return;
        }

        if (entering_count != 1 || function.blocks[get_index(*loop.entering_block)].instructions.back().operation != opcode::jump) {
            loop.entering_block.reset();
        }

        const size_t loop_index = p_loops.size();
        std::vector<size_t> ordered_indexes = {ordered_index};
        visited_loops[ordered_index] = loop_index;

        while (!open_blocks.empty()) {
            const size_t block = open_blocks.back();
            open_blocks.pop_back();

            if (visited_loops[block] != loop_index) {
                visited_loops[block] = loop_index;
                ordered_indexes.push_back(block);
                open_blocks.append_range(p_dominance->get_predecessors(block));
            }
        }

        std::ranges::sort(ordered_indexes);
        loop.blocks.reserve(ordered_indexes.size());

        for (const size_t block : ordered_indexes) {
            loop.blocks.push_back(ordered_blocks[block]);
        }

        p_loops.push_back(std::move(loop));
        find_outer_loops(loop_index);
    }

    void loop_structure::find_outer_loops(const size_t loop) {
        for (const auto block : p_loops[loop].blocks) {
            auto &innermost_loop = p_innermost_loops[get_index(block)];

            if (innermost_loop == p_no_loop) {
                innermost_loop = loop;
                continue;
            }

            size_t outermost_loop = innermost_loop;

            while (p_loops[outermost_loop].outer_loop) {
                outermost_loop = *p_loops[outermost_loop].outer_loop;
            }

            if (outermost_loop != loop) {
                p_loops[outermost_loop].outer_loop = loop;
            }
        }
    }

    bool loop_structure::add_entering_blocks(bytecode_function &function, size_t room) const {
        const size_t old_block_count = function.blocks.size();
        //for each block the one that is placed in front of it
        std::vector<std::optional<block_number>> entering_blocks(old_block_count);

        for (size_t loop_index = 0; loop_index < p_loops.size(); ++loop_index) {
            const auto &loop = p_loops[loop_index];
            const auto parameters = function.blocks[get_index(loop.first_block)].parameters;
            const size_t size = 1 + parameters.size();

            //the start of the function enters the first block, which no target can change
            if (loop.entering_block || loop.first_block == block_number{0} || size > room) {
                continue;
            }

            room -= size;
            const auto new_block = create_number<block_number>(function.blocks.size());

            for (size_t index = 0; index < old_block_count; ++index) {
                if (contains(loop_index, create_number<block_number>(index))) {
                    continue;
                }

                const auto &last_instruction = function.blocks[index].instructions.back();

                for (size_t target = 0; target < get_targets(function, last_instruction).size(); ++target) {
                    if (auto &block = function.targets[last_instruction.reference + target].block; block == loop.first_block) {
                        block = new_block;
                    }
                }
            }

            bytecode_block entering_block;
            const auto first_argument = static_cast<uint32_t>(function.operands.size());

            for (const auto parameter : parameters) {
                const auto new_parameter = create_number<register_number>(function.register_types.size());
                const auto type = function.register_types[get_index(parameter)];
                function.register_types.push_back(type);
                function.operands.push_back(new_parameter);
                entering_block.parameters.push_back(new_parameter);
            }

            entering_block.instructions.push_back({.first_operand = first_argument, .reference = static_cast<uint32_t>(function.targets.size()), .operation = opcode::jump});
            function.targets.push_back({.block = loop.first_block, .first_argument = first_argument, .argument_count = static_cast<uint32_t>(parameters.size())});
            function.blocks.push_back(std::move(entering_block));
            entering_blocks[get_index(loop.first_block)] = new_block;
        }

        if (function.blocks.size() == old_block_count) {
            return false;
        }

        std::vector<block_number> order;
        order.reserve(function.blocks.size());

        for (size_t index = 0; index < old_block_count; ++index) {
            //directly before the loop, so that the backend needs no jump between the two
            if (entering_blocks[index]) {
                order.push_back(*entering_blocks[index]);
            }

            order.push_back(create_number<block_number>(index));
        }

        function_rewriter::order_blocks(function, order);

        return true;
    }

    void loop_structure::find_register_blocks(const bytecode_function &function) {
        p_register_blocks.resize(function.register_types.size());

        for (size_t index = 0; index < function.blocks.size(); ++index) {
            const auto number = create_number<block_number>(index);

            for (const auto parameter : function.blocks[index].parameters) {
                p_register_blocks[get_index(parameter)] = number;
            }

            for (const auto &instruction : function.blocks[index].instructions) {
                for (size_t result = 0; result < instruction.result_count; ++result) {
                    p_register_blocks[get_index(instruction.result) + result] = number;
                }
            }
        }
    }

    std::span<const bytecode_loop> loop_structure::get_loops() const {
        return p_loops;
    }

    const block_dominance &loop_structure::get_dominance() const {
        return *p_dominance;
    }

    bool loop_structure::contains(const size_t loop, const block_number block) const {
        for (auto current_loop = find_innermost_loop(block); current_loop; current_loop = p_loops[*current_loop].outer_loop) {
            if (*current_loop == loop) {
                return true;
            }
        }

        return false;
    }

    std::optional<size_t> loop_structure::find_innermost_loop(const block_number block) const {
        const size_t loop = p_innermost_loops[get_index(block)];

        return loop == p_no_loop ? std::nullopt : std::optional(loop);
    }

    size_t loop_structure::get_incoming_count(const block_number block) const {
        return p_incoming_counts[get_index(block)];
    }

    block_number loop_structure::get_block(const register_number value) const {
        return p_register_blocks[get_index(value)];
    }

    bool loop_structure::is_from_before(const size_t loop, const register_number value) const {
        return !contains(loop, get_block(value));
    }

    void loop_structure::move_before(bytecode_function &function, const size_t loop, const block_number block, const std::span<const size_t> indexes) {
        if (indexes.empty()) {
            return;
        }

        const auto entering_block = *p_loops[loop].entering_block;
        auto &old_instructions = function.blocks[get_index(block)].instructions;
        auto &new_instructions = function.blocks[get_index(entering_block)].instructions;
        std::vector<instruction> moved_instructions;
        moved_instructions.reserve(indexes.size());

        for (const size_t index : indexes) {
            const auto &moved_instruction = old_instructions[index];
            moved_instructions.push_back(moved_instruction);

            for (size_t result = 0; result < moved_instruction.result_count; ++result) {
                p_register_blocks[get_index(moved_instruction.result) + result] = entering_block;
            }
        }

        size_t index = 0;
        std::erase_if(old_instructions, [&](const instruction &) {
            return std::ranges::binary_search(indexes, index++);
        });
        new_instructions.insert(std::prev(new_instructions.end()), moved_instructions.begin(), moved_instructions.end());
    }
} // shade
