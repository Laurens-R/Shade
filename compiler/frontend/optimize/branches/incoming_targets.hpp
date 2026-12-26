//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_INCOMING_TARGETS_HPP
#define SHADE_INCOMING_TARGETS_HPP

#include <cstddef>
#include <vector>

#include <shared/bytecode/block_targets.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    /// The number of targets that refer to each block, with its number as the index.
    inline std::vector<size_t> count_incoming_targets(const bytecode_function &function) {
        std::vector<size_t> counts(function.blocks.size(), 0);

        for (const auto &block : function.blocks) {
            for (const auto &target : get_targets(function, block.instructions.back())) {
                ++counts[get_index(target.block)];
            }
        }

        return counts;
    }
} // shade

#endif //SHADE_INCOMING_TARGETS_HPP
