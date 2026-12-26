//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "conversion_lowering.hpp"

#include <shared/bytecode/opcode.hpp>

#include "../../../backend_exception.hpp"

namespace shade {
    void conversion_lowering::lower(lowering_context &context, const instruction &instruction) {
        const auto &conversions = context.code.conversions;
        const auto result = context.get_result(instruction);
        const auto value = context.get_operand(instruction, 0);

        switch (instruction.operation) {
            case opcode::extend_unsigned:
                //a bool can become an i8, which has the same size
                if (result.type == value.type) {
                    context.code.values.copy(result, value);
                } else {
                    conversions.extend_unsigned(result, value);
                }

                break;
            case opcode::integer_to_address:
                context.code.values.copy(result, value);
                break;
            case opcode::extend_signed:
                conversions.extend_signed(result, value);
                break;
            case opcode::truncate:
                conversions.truncate(result, value);
                break;
            case opcode::signed_to_float:
                conversions.signed_to_float(result, value);
                break;
            case opcode::unsigned_to_float:
                conversions.unsigned_to_float(result, value);
                break;
            case opcode::float_to_signed:
                conversions.float_to_signed(result, value);
                break;
            case opcode::float_to_unsigned:
                conversions.float_to_unsigned(result, value);
                break;
            case opcode::float_extend:
                conversions.float_extend(result, value);
                break;
            case opcode::float_truncate:
                conversions.float_truncate(result, value);
                break;
            default:
                throw backend_exception("The instruction belongs to another domain.");
        }
    }
} // shade
