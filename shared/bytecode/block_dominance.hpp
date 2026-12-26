//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_BLOCK_DOMINANCE_HPP
#define SHADE_BLOCK_DOMINANCE_HPP

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

#include "../utils/grouped_values.hpp"
#include "bytecode_function.hpp"
#include "bytecode_number.hpp"

namespace shade {
    /// Tells which blocks dominate which: a block dominates another one if every path from the start of the function to the other one goes through it. The structure of the blocks must be correct, see `block_verifier`.
    class block_dominance {
        private:
            static constexpr size_t p_no_number = std::numeric_limits<size_t>::max();

            /// The place of a block in the tree in which each block is below the closest one that dominates it. The blocks below a block have the numbers directly after its own.
            struct tree_place {
                size_t number = p_no_number;
                /// The number of blocks below this one, and the block itself.
                size_t block_count = 1;
            };

            /// The place of each block, without a number if the block cannot be reached.
            std::vector<tree_place> p_tree_places;
            std::vector<block_number> p_ordered_blocks;
            grouped_values p_predecessors;
            /// For each of the ordered blocks the closest other one that dominates it, as its index in the ordered blocks. The first block has itself.
            std::vector<size_t> p_immediate_dominators;

            /// For each block the ones that continue with it. Every block is written as its index in the ordered blocks.
            static grouped_values find_predecessors(const bytecode_function &function, const std::vector<block_number> &ordered_blocks);

            /// For each block the closest other one that dominates it. Every block is written as its index in the ordered blocks.
            static std::vector<size_t> find_immediate_dominators(const grouped_values &predecessors);

            void fill_tree_places();

        public:
            explicit block_dominance(const bytecode_function &function);

            /// Only what `get_ordered_blocks` gives, for code that does not need the rest.
            static std::vector<block_number> find_ordered_blocks(const bytecode_function &function);

            /// The blocks that can be reached, in reverse postorder: each block comes before the ones that it dominates.
            [[nodiscard]] std::span<const block_number> get_ordered_blocks() const;

            /// The same blocks in another order: directly after a block come all blocks that it dominates.
            [[nodiscard]] std::vector<block_number> get_tree_ordered_blocks() const;

            /// For each of the ordered blocks the closest other one that dominates it, as its index in the ordered blocks. The first block has itself.
            [[nodiscard]] std::span<const size_t> get_immediate_dominators() const;

            /// The blocks that continue with one of the ordered blocks. Every block is written as its index in the ordered blocks.
            [[nodiscard]] std::span<const uint32_t> get_predecessors(size_t ordered_index) const;

            /// Whether there is a path from the start of the function to the block.
            [[nodiscard]] bool is_reachable(block_number block) const;

            /// A block dominates itself. A block that cannot be reached has no other relations.
            [[nodiscard]] bool dominates(block_number dominator, block_number block) const;
    };
} // shade

#endif //SHADE_BLOCK_DOMINANCE_HPP
