//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "reachable_blocks.hpp"

#include "block_targets.hpp"

namespace shade {
    reachable_blocks::reachable_blocks(const bytecode_function &function) : p_is_reachable(function.blocks.size(), false) {
        //a list instead of recursion, because a large function would use too much of the stack
        std::vector next_blocks = {block_number{0}};
        p_is_reachable[0] = true;

        while (!next_blocks.empty()) {
            const auto &block = function.blocks[get_index(next_blocks.back())];
            next_blocks.pop_back();

            for (const auto &target : get_targets(function, block.instructions.back())) {
                if (!contains(target.block)) {
                    p_is_reachable[get_index(target.block)] = true;
                    next_blocks.push_back(target.block);
                }
            }
        }
    }

    bool reachable_blocks::contains(const block_number block) const {
        return p_is_reachable[get_index(block)];
    }
} // shade
