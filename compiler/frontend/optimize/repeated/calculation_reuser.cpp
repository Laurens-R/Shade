//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "calculation_reuser.hpp"

#include <shared/bytecode/instruction_effect.hpp>

#include "../instruction_effects.hpp"
#include "../joined_comparison.hpp"

namespace shade {
    calculation_reuser::calculation_reuser(const bytecode_function &function, equal_instructions &equal_instructions) : p_function(function), p_equal_instructions(equal_instructions) {
    }

    std::optional<register_number> calculation_reuser::find_result(const block_number block, const instruction &instruction) {
        if (get_effect(instruction) != instruction_effect::none) {
            return std::nullopt;
        }

        //one operation is better than using an earlier result. The instruction is never the last one of the block.
        if (can_be_joined(p_function, instruction, *(&instruction + 1))) {
            return std::nullopt;
        }

        return p_equal_instructions.find_or_add(instruction, block);
    }
} // shade
