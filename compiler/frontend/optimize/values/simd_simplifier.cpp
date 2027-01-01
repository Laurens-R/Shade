//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "simd_simplifier.hpp"

#include <array>

#include <shared/bytecode/opcode.hpp>

namespace shade {
    bool simd_simplifier::simplify_reinterpret(value_context &context, instruction &instruction) {
        const auto *const definition = context.get_definition(context.get_operands(instruction)[0]);

        if (definition == nullptr || definition->operation != opcode::simd_reinterpret) {
            return false;
        }

        const auto value = context.get_operands(*definition)[0];

        if (context.get_type(value) == instruction.type) {
            context.replace_result(instruction, value);
        } else {
            context.set_operands(instruction, std::array{value});
        }

        return true;
    }

    bool simd_simplifier::simplify(value_context &context, instruction &instruction) {
        if (instruction.operation == opcode::simd_reinterpret) {
            return simplify_reinterpret(context, instruction);
        }

        const auto number = context.find_constant(context.get_operands(instruction)[0]);

        if (!number) {
            return false;
        }

        context.make_repeated_constant(instruction, instruction.type, *number);

        return true;
    }
} // shade
