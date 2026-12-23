//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_LOOP_BLOCKS_HPP
#define SHADE_LOOP_BLOCKS_HPP

#include <optional>

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    /// Where `break` and `continue` go in the loop around them.
    struct loop_blocks {
        /// The target of `continue`: the condition of a `while`, or the update of a `for`.
        block_number next_pass{};
        /// The target of `break`. Empty as long as nothing goes there, see /docs/compiler/code-generation/translation.md#loops.
        std::optional<block_number> end;
    };
} // shade

#endif //SHADE_LOOP_BLOCKS_HPP
