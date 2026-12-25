//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_REGISTER_USES_HPP
#define SHADE_REGISTER_USES_HPP

#include <cstdint>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/reachable_blocks.hpp>

#include "known_values.hpp"

namespace shade {
    /// Knows when a register of the bytecode is used for the last time. See /docs/compiler/code-generation/backend.md#using-a-register-again.
    class register_uses {
        private:
            struct register_use {
                /// How often it is still used.
                uint32_t count = 0;
                block_number block{};
                bool is_used = false;
                bool is_in_one_block = true;
            };

            /// With the number of the register as the index.
            std::vector<register_use> p_uses;

            /// The value is made or used in this block.
            void add_block(register_number value, block_number block);
            void add_use(register_number value, block_number block);

        public:
            register_uses(const bytecode_function &function, const reachable_blocks &blocks, const known_values &known);

            /// Whether the value is made and used in one block, and nothing else needs its register.
            [[nodiscard]] bool is_in_one_block(register_number value) const;

            /// How often the value is still used by code that has not been lowered.
            [[nodiscard]] uint32_t get_count(register_number value) const;

            /// One use has been lowered. Returns whether it was the last one.
            bool remove_use(register_number value);
    };
} // shade

#endif //SHADE_REGISTER_USES_HPP
