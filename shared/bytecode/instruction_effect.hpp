//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_INSTRUCTION_EFFECT_HPP
#define SHADE_INSTRUCTION_EFFECT_HPP

#include <cstdint>

namespace shade {
    /// What an instruction does, next to giving a result. See /docs/compiler/code-generation/code-organisation.md#properties-of-an-instruction.
    enum class instruction_effect : uint8_t {
        /// It only gives a result, which depends on nothing but its operands.
        none,
        /// The result also depends on memory. Without a use of the result, nobody notices the instruction.
        reads_memory,
        writes_memory,
        /// It gives a runtime error if its condition does not hold.
        can_fail,
        /// It can do anything.
        calls,
        ends_block
    };
} // shade

#endif //SHADE_INSTRUCTION_EFFECT_HPP
