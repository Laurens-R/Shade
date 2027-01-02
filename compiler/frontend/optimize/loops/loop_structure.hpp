//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_LOOP_STRUCTURE_HPP
#define SHADE_LOOP_STRUCTURE_HPP

#include <cstddef>
#include <limits>
#include <optional>
#include <span>
#include <vector>

#include <shared/bytecode/block_dominance.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    struct bytecode_loop {
        /// The block that every round starts with. It dominates all others.
        block_number first_block{};
        /// The only block outside the loop that continues with it. It ends with a `jump`. Empty if there is none, and no room to add it.
        std::optional<block_number> entering_block;
        /// The blocks that go back to the first one.
        std::vector<block_number> returning_blocks;
        /// All blocks, also those of the loops inside it. Each one comes after the blocks that dominate it.
        std::vector<block_number> blocks;
        /// The closest loop around this one.
        std::optional<size_t> outer_loop;
    };

    /// The loops of a function, from the inside to the outside. Instructions can be moved and removed while it is used, but the blocks must stay. See /docs/compiler/optimizer.md#8-loops.
    class loop_structure {
        private:
            static constexpr size_t p_no_loop = std::numeric_limits<size_t>::max();

            std::vector<bytecode_loop> p_loops;
            /// For each block the smallest loop that it is in.
            std::vector<size_t> p_innermost_loops;
            std::vector<size_t> p_incoming_counts;
            /// The block in which each register gets its value.
            std::vector<block_number> p_register_blocks;
            std::optional<block_dominance> p_dominance;

            void find_loops(const bytecode_function &function);
            void add_loop(const bytecode_function &function, size_t ordered_index, std::vector<size_t> &visited_loops);
            void find_outer_loops(size_t loop);
            void find_register_blocks(const bytecode_function &function);

            /// Whether a block was added.
            bool add_entering_blocks(bytecode_function &function, size_t room) const;

        public:
            /// Most functions have no loop, so this is asked first. It can be true for a function without one.
            [[nodiscard]] static bool can_have_loops(const bytecode_function &function);

            /// Adds a block before each loop that does not have a single one that enters it.
            loop_structure(bytecode_function &function, size_t room);

            [[nodiscard]] std::span<const bytecode_loop> get_loops() const;
            [[nodiscard]] const block_dominance &get_dominance() const;

            [[nodiscard]] bool contains(size_t loop, block_number block) const;
            /// The smallest loop that the block is in.
            [[nodiscard]] std::optional<size_t> find_innermost_loop(block_number block) const;
            /// How many targets continue with the block.
            [[nodiscard]] size_t get_incoming_count(block_number block) const;

            [[nodiscard]] block_number get_block(register_number value) const;
            /// Whether the register already has its value when the loop starts.
            [[nodiscard]] bool is_from_before(size_t loop, register_number value) const;

            /// Moves instructions of one block of the loop to the end of the block that enters it. The indexes are in ascending order.
            void move_before(bytecode_function &function, size_t loop, block_number block, std::span<const size_t> indexes);
    };
} // shade

#endif //SHADE_LOOP_STRUCTURE_HPP
