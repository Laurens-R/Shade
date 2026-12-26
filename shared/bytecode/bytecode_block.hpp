//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_BYTECODE_BLOCK_HPP
#define SHADE_BYTECODE_BLOCK_HPP

#include <cstdint>
#include <vector>

#include "bytecode_number.hpp"
#include "instruction.hpp"

namespace shade {
    /// A list of instructions that always run after each other. Only the last one continues somewhere else.
    struct bytecode_block {
        std::vector<register_number> parameters;
        std::vector<instruction> instructions;

        bool operator==(const bytecode_block &) const = default;
    };

    /// A block that an instruction can continue with, and the values for its parameters.
    struct block_target {
        block_number block{};
        /// The place of the first argument in `operands` of the function.
        uint32_t first_argument = 0;
        uint32_t argument_count = 0;

        bool operator==(const block_target &) const = default;
    };
} // shade

#endif //SHADE_BYTECODE_BLOCK_HPP
