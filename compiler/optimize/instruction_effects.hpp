//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_INSTRUCTION_EFFECTS_HPP
#define SHADE_INSTRUCTION_EFFECTS_HPP

#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/instruction_effect.hpp>
#include <shared/bytecode/opcode.hpp>
#include <shared/bytecode/opcode_table.hpp>
#include <shared/bytecode/runtime_function.hpp>

namespace shade {
    /// The effect of an instruction, also for the call of a runtime function.
    constexpr instruction_effect get_effect(const instruction &instruction) {
        if (instruction.operation == opcode::call_runtime) {
            return get_effect(static_cast<runtime_function>(instruction.reference));
        }

        return get_properties(instruction.operation).effect;
    }

    /// Whether nobody notices that the instruction is left out if its result is not used.
    constexpr bool only_gives_result(const instruction &instruction) {
        const auto effect = get_effect(instruction);

        return effect == instruction_effect::none || effect == instruction_effect::reads_memory;
    }
} // shade

#endif //SHADE_INSTRUCTION_EFFECTS_HPP
