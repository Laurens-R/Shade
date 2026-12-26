//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "instruction_removals.hpp"

#include <shared/bytecode/instruction.hpp>

namespace shade {
    instruction_removals::instruction_removals(const bytecode_function &function) {
        size_t count = 0;
        p_first_indexes.reserve(function.blocks.size());

        for (const auto &block : function.blocks) {
            p_first_indexes.push_back(count);
            count += block.instructions.size();
        }

        p_is_removed.resize(count, false);
    }

    void instruction_removals::add(const block_number block, const size_t index) {
        p_is_removed[p_first_indexes[get_index(block)] + index] = true;
        p_is_empty = false;
    }

    void instruction_removals::apply(bytecode_function &function) const {
        if (p_is_empty) {
            return;
        }

        size_t index = 0;

        for (auto &block : function.blocks) {
            std::erase_if(block.instructions, [&](const instruction &) {
                return p_is_removed[index++];
            });
        }
    }
} // shade
