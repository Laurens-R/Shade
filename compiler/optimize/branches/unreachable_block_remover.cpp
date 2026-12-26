//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "unreachable_block_remover.hpp"

#include <algorithm>
#include <cstddef>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/reachable_blocks.hpp>

#include "../function_rewriter.hpp"

namespace shade {
    void unreachable_block_remover::run(bytecode_function &function) {
        //every change needs a second block
        if (function.blocks.size() == 1) {
            return;
        }

        const reachable_blocks reachable(function);
        std::vector<bool> is_kept(function.blocks.size());

        for (size_t index = 0; index < is_kept.size(); ++index) {
            is_kept[index] = reachable.contains(create_number<block_number>(index));
        }

        if (std::ranges::contains(is_kept, false)) {
            function_rewriter::keep_blocks(function, is_kept);
        }
    }
} // shade
