//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "check_lowering.hpp"

#include <shared/bytecode/opcode.hpp>
#include <shared/bytecode/runtime_error_kind.hpp>

#include "../backend_exception.hpp"
#include "../execution_error.hpp"
#include "../machine/comparison_kind.hpp"

namespace shade {
    namespace {
        void fail_if_zero(lowering_context &context, const instruction &instruction, const machine_register value, const execution_error_kind error) {
            context.code.comparisons.jump_if(integer_comparison::equal, value, context.create_constant(value.type, 0), context.add_failure(instruction, error));
        }
    }

    void check_lowering::lower(lowering_context &context, const instruction &instruction) {
        const auto value = context.get_operand(instruction, 0);

        switch (instruction.operation) {
            case opcode::check_null:
                fail_if_zero(context, instruction, value, execution_error_kind::null_value);
                break;
            case opcode::check_divisor:
                fail_if_zero(context, instruction, value, execution_error_kind::division_by_zero);
                break;
            case opcode::check:
                fail_if_zero(context, instruction, value, get_execution_error(static_cast<runtime_error_kind>(instruction.reference)));
                break;
            case opcode::check_bounds:
                //the length is the second operand
                context.code.comparisons.jump_if(integer_comparison::less_equal_unsigned, context.get_operand(instruction, 1), value, context.add_failure(instruction, execution_error_kind::index_out_of_bounds));
                break;
            case opcode::check_released:
                throw backend_exception("The instruction check_released is not supported yet.");
            default:
                throw backend_exception("The instruction belongs to another domain.");
        }
    }
} // shade
