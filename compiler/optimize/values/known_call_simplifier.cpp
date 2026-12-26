//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "known_call_simplifier.hpp"

#include <shared/bytecode/opcode.hpp>

namespace shade {
    bool known_call_simplifier::simplify(value_context &context, instruction &instruction) {
        if (instruction.operation != opcode::call_address) {
            return false;
        }

        const auto operands = context.get_operands(instruction);
        const auto *const address = context.get_definition(operands[0]);

        if (address == nullptr || address->operation != opcode::function_address) {
            return false;
        }

        const auto &called = context.get_program().functions[address->reference].signature;
        const auto &expected = context.get_program().signatures[instruction.reference];

        if (called.parameters != expected.parameters || called.results != expected.results || (called.has_object && !expected.has_object)) {
            return false;
        }

        const auto arguments = operands.subspan(1);
        const bool has_unused_object = expected.has_object && !called.has_object;
        instruction.operation = opcode::call;
        instruction.reference = address->reference;
        context.set_operands(instruction, has_unused_object ? arguments.first(arguments.size() - 1) : arguments);

        return true;
    }
} // shade
