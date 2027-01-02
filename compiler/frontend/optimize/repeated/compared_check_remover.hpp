//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_COMPARED_CHECK_REMOVER_HPP
#define SHADE_COMPARED_CHECK_REMOVER_HPP

#include <cstddef>
#include <optional>
#include <vector>

#include <shared/bytecode/block_dominance.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/instruction.hpp>

#include "../register_definitions.hpp"

namespace shade {
    /// Finds each `check_bounds` that only runs after a `branch` has found that the index is less than the length. The blocks must be visited in the tree order of the dominance. See /docs/compiler/optimizer.md#4-equal-calculations-and-checks.
    class compared_check_remover {
        private:
            /// What is certain in a block, and in all blocks that it dominates.
            struct known_comparison {
                register_number index = no_register;
                register_number length = no_register;
                block_number block{};
            };

            const bytecode_function &p_function;
            const register_definitions &p_definitions;
            const block_dominance &p_dominance;
            const std::vector<size_t> p_incoming_counts;
            /// Of blocks that still have to be visited, with the number of the block as the index.
            std::vector<std::optional<known_comparison>> p_next_comparisons;
            /// Of the current block and those that dominate it.
            std::vector<known_comparison> p_comparisons;

        public:
            compared_check_remover(const bytecode_function &function, const register_definitions &definitions, const block_dominance &dominance);

            /// Must be called before the first instruction of each block.
            void start_block(block_number block);
            /// Must be called after the last instruction of each block.
            void end_block(block_number block);

            /// False for every other instruction.
            [[nodiscard]] bool can_remove(const instruction &instruction) const;
    };
} // shade

#endif //SHADE_COMPARED_CHECK_REMOVER_HPP
