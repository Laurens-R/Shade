//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_INDEX_RANGES_HPP
#define SHADE_INDEX_RANGES_HPP

#include <cstdint>
#include <optional>
#include <utility>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/instruction.hpp>

#include "../register_definitions.hpp"
#include "counted_loops.hpp"
#include "loop_structure.hpp"

namespace shade {
    /// The values of a register in the rounds of a counted loop. They are read as signed.
    struct index_range {
        int64_t smallest = 0;
        int64_t largest = 0;
        /// The loop of the counter that the register is calculated from.
        const counted_loop *loop = nullptr;
    };

    /// Finds the values that an index can have in a counted loop. See /docs/compiler/optimizer.md#checks-of-an-index.
    class index_ranges {
        private:
            const bytecode_function &p_function;
            const loop_structure &p_loops;
            const counted_loops &p_counted;
            const register_definitions &p_definitions;

            /// The operand to which the instruction adds or from which it subtracts a constant, and that constant with its sign.
            [[nodiscard]] std::optional<std::pair<register_number, int64_t>> find_distance(const instruction &instruction) const;

        public:
            /// All of them must exist as long as this object.
            index_ranges(const bytecode_function &function, const loop_structure &loops, const counted_loops &counted, const register_definitions &definitions);

            [[nodiscard]] std::optional<uint64_t> find_constant(register_number value) const;

            /// The loop of the counter, if the block is only reached when its condition is true.
            [[nodiscard]] const counted_loop *find_loop(register_number counter, block_number block) const;

            /// The values of a counter, or of a counter that is extended and to which constants are added. Empty if they are not known, or if a calculation could wrap around.
            [[nodiscard]] std::optional<index_range> find_range(register_number value, block_number block) const;
    };
} // shade

#endif //SHADE_INDEX_RANGES_HPP
