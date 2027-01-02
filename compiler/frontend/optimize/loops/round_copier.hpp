//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_ROUND_COPIER_HPP
#define SHADE_ROUND_COPIER_HPP

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/instruction.hpp>

#include "counted_loops.hpp"
#include "loop_structure.hpp"

namespace shade {
    /// Adds copies of the rounds of a counted loop to the end of a function. Only its first block can go to the end of the loop. The loop itself does not change.
    class round_copier {
        private:
            bytecode_function &p_function;
            block_number p_first_block;
            /// The blocks that are copied. Each one comes after the blocks that dominate it.
            std::vector<block_number> p_blocks;
            /// For each old block and register the one in the last copy. Everything from before the loop stays the same.
            std::vector<block_number> p_new_blocks;
            std::vector<register_number> p_new_registers;

            /// Copies the operands or arguments to the end of the list, and returns the place of the first one.
            uint32_t copy_operands(size_t first_operand, size_t count);
            [[nodiscard]] instruction copy_instruction(const instruction &old_instruction, block_number next_block);
            /// Gives the results in the copy their own registers.
            void add_registers(const instruction &old_instruction);

        public:
            /// The blocks of the loop, and those with a `return` or `exit` that it can go to. Empty if another block than the first one can go to the end of the loop.
            [[nodiscard]] static std::optional<std::vector<block_number>> find_blocks(const bytecode_function &function, const loop_structure &loops, size_t loop, const counted_loop &counted);

            round_copier(bytecode_function &function, block_number first_block, std::vector<block_number> blocks);

            /// The size of one round, as `bytecode_size` counts it.
            [[nodiscard]] size_t get_round_size() const;

            /// The first block of the next copy, or of one after it.
            [[nodiscard]] block_number get_new_block(size_t round) const;

            /// Adds the blocks of one round without its condition, as if it is true. The values are those of the parameters of the first block. The round ends with a jump to `next_block`, which gets the values for the next round if `has_arguments`. Returns these values.
            std::vector<register_number> add_round(std::span<const register_number> values, block_number next_block, bool has_arguments);
    };
} // shade

#endif //SHADE_ROUND_COPIER_HPP
