//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_FUNCTION_REWRITER_HPP
#define SHADE_FUNCTION_REWRITER_HPP

#include <span>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    /// Changes a function as a whole, for the passes that leave something out.
    class function_rewriter {
        public:
            /// Removes the other blocks, with the block number as the index. None of the blocks that stay can continue with one of these.
            static void keep_blocks(bytecode_function &function, const std::vector<bool> &is_kept);

            /// Changes the order of the blocks, which contains each of them once. The first one stays the start of the function.
            static void order_blocks(bytecode_function &function, std::span<const block_number> order);

            /// Gives everything that is still used new numbers without gaps: the registers, slots, operands, targets and positions. A pass can leave out instructions without doing this, but the function is only correct afterwards.
            static void renumber(bytecode_function &function);
    };
} // shade

#endif //SHADE_FUNCTION_REWRITER_HPP
