//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "constant_lowering.hpp"

#include <shared/bytecode/opcode.hpp>

#include "../../../backend_exception.hpp"

namespace shade {
    void constant_lowering::lower(lowering_context &context, const instruction &instruction) {
        //the instructions that use it contain the value themselves
        if (context.known.contains(instruction.result)) {
            return;
        }

        const auto &code = context.code;
        const auto result = context.get_result(instruction);

        switch (instruction.operation) {
            case opcode::constant:
                code.values.constant(result, instruction.fixed_value);
                break;
            case opcode::function_address:
                code.values.code_address(result, context.program.functions[instruction.reference]);
                break;
            case opcode::offset_address:
                code.integers.add(result, context.get_operand(instruction, 0), machine_constant{instruction.fixed_value});
                break;
            case opcode::element_address:
                code.values.element_address(result, context.get_operand(instruction, 0), context.get_operand(instruction, 1), instruction.fixed_value);
                break;
            default:
                throw backend_exception("The instruction belongs to another domain.");
        }
    }
} // shade
