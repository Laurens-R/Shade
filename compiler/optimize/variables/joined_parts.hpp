//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_JOINED_PARTS_HPP
#define SHADE_JOINED_PARTS_HPP

#include <cstddef>
#include <cstdint>
#include <span>

#include <shared/bytecode/block_dominance.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/utils/grouped_values.hpp>

#include "slot_uses.hpp"

namespace shade {
    /// Finds the blocks that need a parameter for a part of a slot: paths with different values join there, and the value is still read afterwards. See /docs/compiler/optimizer.md#2-variables-in-registers.
    class joined_parts {
        private:
            const bytecode_function &p_function;
            const block_dominance &p_dominance;
            /// For each part, the blocks that write it, and the blocks that read it before they write it. In this class, every block is its index in the ordered blocks of the dominance.
            grouped_values p_writing_blocks;
            grouped_values p_reading_blocks;
            /// For each block of the function the parts that become a parameter.
            grouped_values p_parameters;

            void find_uses(const slot_uses &uses);

            /// For each block the ones where its values can meet others: the first blocks that it does not dominate.
            [[nodiscard]] grouped_values find_joining_blocks() const;

            void find_parameters();

        public:
            joined_parts(const bytecode_function &function, const block_dominance &dominance, const slot_uses &uses);

            [[nodiscard]] std::span<const uint32_t> get_parameters(block_number block) const;

            /// The number of arguments that all targets together get.
            [[nodiscard]] size_t get_argument_count() const;
    };
} // shade

#endif //SHADE_JOINED_PARTS_HPP
