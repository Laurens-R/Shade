//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_INSTRUCTION_REMOVALS_HPP
#define SHADE_INSTRUCTION_REMOVALS_HPP

#include <cstddef>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    /// The instructions that a pass wants to leave out. They stay in their place until all of them are known, because `register_definitions` refers to them.
    class instruction_removals {
        private:
            /// For each block the number of instructions in the blocks before it.
            std::vector<size_t> p_first_indexes;
            std::vector<bool> p_is_removed;
            bool p_is_empty = true;

        public:
            explicit instruction_removals(const bytecode_function &function);

            void add(block_number block, size_t index);

            /// The function must still have the same instructions as at the start.
            void apply(bytecode_function &function) const;
    };
} // shade

#endif //SHADE_INSTRUCTION_REMOVALS_HPP
