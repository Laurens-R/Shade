//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "address_simplifier.hpp"

#include <shared/bytecode/opcode.hpp>

namespace shade {
    bool address_simplifier::simplify(value_context &context, instruction &instruction) {
        bool is_changed = false;

        if (instruction.operation == opcode::element_address) {
            if (const auto index = context.find_constant(context.get_operands(instruction)[1])) {
                //the index stays behind in the operands of the function, where nothing uses it
                instruction.fixed_value *= *index;
                instruction.operation = opcode::offset_address;
                instruction.operand_count = 1;
                is_changed = true;
            }
        }

        if (instruction.operation != opcode::offset_address) {
            return false;
        }

        //this one has been simplified already, so its own operand is never another offset
        if (const auto *const base = context.get_definition(context.get_operands(instruction)[0]); base != nullptr && base->operation == opcode::offset_address) {
            instruction.fixed_value += base->fixed_value;
            context.set_operands(instruction, context.get_operands(*base));
            is_changed = true;
        }

        if (instruction.fixed_value == 0) {
            context.replace_result(instruction, context.get_operands(instruction)[0]);
            is_changed = true;
        }

        return is_changed;
    }
} // shade
