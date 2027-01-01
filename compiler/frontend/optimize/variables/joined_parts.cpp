//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "joined_parts.hpp"

#include <limits>
#include <vector>

#include <shared/bytecode/block_targets.hpp>
#include <shared/bytecode/opcode.hpp>

namespace shade {
    namespace {
        constexpr uint32_t no_index = std::numeric_limits<uint32_t>::max();
    }

    joined_parts::joined_parts(const bytecode_function &function, const block_dominance &dominance, const slot_uses &uses) : p_function(function), p_dominance(dominance), p_writing_blocks(uses.get_parts().size()), p_reading_blocks(uses.get_parts().size()), p_parameters(function.blocks.size()) {
        //without another block, no value has to go from one to the next
        if (function.blocks.size() > 1) {
            find_uses(uses);
            find_parameters();
        }

        p_parameters.finish();
    }

    void joined_parts::find_uses(const slot_uses &uses) {
        const auto ordered_blocks = p_dominance.get_ordered_blocks();
        const size_t part_count = uses.get_parts().size();
        //for each part the last block that was added, so that a block is only added once
        std::vector<uint32_t> last_writing_blocks(part_count, no_index);
        std::vector<uint32_t> last_reading_blocks(part_count, no_index);

        for (size_t index = 0; index < ordered_blocks.size(); ++index) {
            const auto block = static_cast<uint32_t>(index);

            for (const auto &instruction : p_function.blocks[get_index(ordered_blocks[index])].instructions) {
                const auto [first, count, element] = uses.get_used_parts(instruction);
                //the other elements keep their value
                const bool is_read = instruction.operation == opcode::load || element.has_value();

                for (size_t part = first; part < first + count; ++part) {
                    if (last_writing_blocks[part] == block) {
                        continue;
                    }

                    if (is_read && last_reading_blocks[part] != block) {
                        p_reading_blocks.add(part, block);
                        last_reading_blocks[part] = block;
                    }

                    if (instruction.operation != opcode::load) {
                        p_writing_blocks.add(part, block);
                        last_writing_blocks[part] = block;
                    }
                }
            }
        }

        p_writing_blocks.finish();
        p_reading_blocks.finish();
    }

    grouped_values joined_parts::find_joining_blocks() const {
        const auto dominators = p_dominance.get_immediate_dominators();
        grouped_values joining_blocks(dominators.size());
        std::vector<uint32_t> last_joining_blocks(dominators.size(), no_index);

        for (size_t index = 0; index < dominators.size(); ++index) {
            const auto predecessors = p_dominance.get_predecessors(index);

            if (predecessors.size() < 2) {
                continue;
            }

            for (size_t block : predecessors) {
                //if another path to the same block has already been here, it has gone up from here as well
                while (block != dominators[index] && last_joining_blocks[block] != index) {
                    joining_blocks.add(block, index);
                    last_joining_blocks[block] = static_cast<uint32_t>(index);
                    block = dominators[block];
                }
            }
        }

        joining_blocks.finish();

        return joining_blocks;
    }

    void joined_parts::find_parameters() {
        const auto joining_blocks = find_joining_blocks();
        const auto ordered_blocks = p_dominance.get_ordered_blocks();
        //for each block the last part for which this was true, so that nothing has to be cleared for the next part
        std::vector<uint32_t> written_part(ordered_blocks.size(), no_index);
        std::vector<uint32_t> needed_part(ordered_blocks.size(), no_index);
        std::vector<uint32_t> joined_part(ordered_blocks.size(), no_index);
        std::vector<uint32_t> new_blocks;

        for (size_t index = 0; index < p_reading_blocks.get_group_count(); ++index) {
            const auto part = static_cast<uint32_t>(index);

            const auto reading_blocks = p_reading_blocks.get(index);
            const auto writing_blocks = p_writing_blocks.get(index);

            //without a block that needs the value of another one, every value stays in its own block
            if (reading_blocks.empty()) {
                continue;
            }

            for (const auto block : writing_blocks) {
                written_part[block] = part;
            }

            //the value is needed at the start of every block from which a reading block can be reached without a write
            new_blocks.assign(reading_blocks.begin(), reading_blocks.end());

            for (const auto block : new_blocks) {
                needed_part[block] = part;
            }

            while (!new_blocks.empty()) {
                const auto block = new_blocks.back();
                new_blocks.pop_back();

                for (const auto predecessor : p_dominance.get_predecessors(block)) {
                    if (written_part[predecessor] != part && needed_part[predecessor] != part) {
                        needed_part[predecessor] = part;
                        new_blocks.push_back(predecessor);
                    }
                }
            }

            //a parameter is a new value itself, that can meet others again
            new_blocks.assign(writing_blocks.begin(), writing_blocks.end());

            while (!new_blocks.empty()) {
                const auto block = new_blocks.back();
                new_blocks.pop_back();

                for (const auto joining_block : joining_blocks.get(block)) {
                    if (needed_part[joining_block] == part && joined_part[joining_block] != part) {
                        joined_part[joining_block] = part;
                        p_parameters.add(get_index(ordered_blocks[joining_block]), part);
                        new_blocks.push_back(joining_block);
                    }
                }
            }
        }
    }

    std::span<const uint32_t> joined_parts::get_parameters(const block_number block) const {
        return p_parameters.get(get_index(block));
    }

    size_t joined_parts::get_argument_count() const {
        size_t count = 0;

        for (const auto &block : p_function.blocks) {
            for (const auto &target : get_targets(p_function, block.instructions.back())) {
                count += get_parameters(target.block).size();
            }
        }

        return count;
    }
} // shade
