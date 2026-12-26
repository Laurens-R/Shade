//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_BLOCK_END_LOWERING_HPP
#define SHADE_BLOCK_END_LOWERING_HPP

#include <shared/bytecode/bytecode_block.hpp>
#include <shared/bytecode/instruction.hpp>

#include "lowering_context.hpp"

namespace shade {
    /// The instructions that end a block. See /docs/compiler/code-generation/bytecode.md#end-of-a-block.
    class block_end_lowering {
        public:
            /// The comparison that becomes one jump with the `branch` at the end of the block, or `nullptr` if there is none. It needs no code of its own.
            [[nodiscard]] static const instruction *find_joined_comparison(const lowering_context &context, const bytecode_block &block);

            static void lower(lowering_context &context, const instruction &instruction);
    };
} // shade

#endif //SHADE_BLOCK_END_LOWERING_HPP
