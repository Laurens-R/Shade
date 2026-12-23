//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_BLOCK_TARGETS_HPP
#define SHADE_BLOCK_TARGETS_HPP

#include <cstddef>
#include <span>

#include "bytecode_block.hpp"
#include "bytecode_function.hpp"
#include "instruction.hpp"
#include "opcode_table.hpp"

namespace shade {
    /// The blocks that the instruction can continue with. Empty for an instruction without targets.
    inline std::span<const block_target> get_targets(const bytecode_function &function, const instruction &instruction) {
        const size_t target_count = get_properties(instruction.operation).target_count;

        //without targets, the reference is the number of something else
        if (target_count == 0) {
            return {};
        }

        return std::span(function.targets).subspan(instruction.reference, target_count);
    }
} // shade

#endif //SHADE_BLOCK_TARGETS_HPP
