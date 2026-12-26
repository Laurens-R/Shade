//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "repeated_check_remover.hpp"

#include <shared/bytecode/instruction_effect.hpp>

#include "../instruction_effects.hpp"

namespace shade {
    repeated_check_remover::repeated_check_remover(equal_instructions &equal_instructions) : p_equal_instructions(equal_instructions) {
    }

    bool repeated_check_remover::can_remove(const instruction &instruction, const block_number block) {
        return get_effect(instruction) == instruction_effect::can_fail && p_equal_instructions.find_or_add(instruction, block).has_value();
    }
} // shade
