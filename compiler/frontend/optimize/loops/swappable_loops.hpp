//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_SWAPPABLE_LOOPS_HPP
#define SHADE_SWAPPABLE_LOOPS_HPP

#include <cstddef>
#include <cstdint>
#include <vector>

#include <shared/bytecode/bytecode_block.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/instruction.hpp>

#include "../memory_places.hpp"
#include "../register_definitions.hpp"
#include "address_steps.hpp"
#include "counted_loops.hpp"
#include "index_ranges.hpp"
#include "loop_structure.hpp"

namespace shade {
    /// Decides whether two loops inside each other can be swapped, and whether that makes them faster. It changes nothing.
    class swappable_loops {
        private:
            const bytecode_function &p_function;
            const loop_structure &p_loops;
            const size_t p_outer;
            const size_t p_inner;
            const counted_loop &p_outer_counted;
            const counted_loop &p_inner_counted;
            const register_definitions &p_definitions;
            const memory_places p_places;
            const index_ranges p_ranges;
            const address_steps p_steps;
            /// For each register whether it has the same value in each round of both loops.
            std::vector<bool> p_is_invariant;
            std::vector<uint32_t> p_use_counts;

            [[nodiscard]] const bytecode_block &get_block(block_number block) const;
            [[nodiscard]] std::vector<block_target> get_targets_of(block_number block) const;
            /// The values that the only block before the loop gives to its parameters, and the values for the next round.
            [[nodiscard]] std::vector<register_number> get_first_values(size_t loop) const;
            [[nodiscard]] std::vector<register_number> get_next_values(size_t loop) const;
            void find_invariants();
            [[nodiscard]] bool has_simple_blocks() const;
            [[nodiscard]] bool has_simple_instructions() const;
            /// Whether nothing after a loop uses a value of its rounds, except for the sums.
            [[nodiscard]] bool has_no_later_uses() const;
            [[nodiscard]] bool has_only_sums() const;
            [[nodiscard]] bool is_sum(register_number sum, register_number next_value) const;
            /// Whether each pair of counters chooses another element, and these never overlap.
            [[nodiscard]] bool has_own_place_in_each_round(const instruction &store, block_number block) const;
            [[nodiscard]] bool has_independent_memory() const;
            [[nodiscard]] bool has_smaller_steps() const;

        public:
            /// Both loops must be counted ones. All parameters must exist as long as this object.
            swappable_loops(const bytecode_function &function, const loop_structure &loops, const counted_loops &counted, const register_definitions &definitions, size_t outer, size_t inner);

            [[nodiscard]] bool can_be_swapped();

            /// Whether the register has the same value in each round of both loops. Only known after `can_be_swapped`.
            [[nodiscard]] bool is_invariant(register_number value) const;
    };
} // shade

#endif //SHADE_SWAPPABLE_LOOPS_HPP
