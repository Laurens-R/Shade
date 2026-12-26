//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "call_lowering.hpp"

#include <cstddef>
#include <vector>

#include <variant>

#include <shared/bytecode/opcode.hpp>

#include "../../../backend_exception.hpp"
#include "c_call_lowering.hpp"
#include "host_call_lowering.hpp"
#include "parameter_passing.hpp"
#include "runtime_call_lowering.hpp"

namespace shade {
    namespace {
        std::vector<machine_register> get_operands(lowering_context &context, const instruction &instruction, const size_t first_index) {
            std::vector<machine_register> operands;

            for (size_t index = first_index; index < instruction.operand_count; index++) {
                operands.push_back(context.get_operand(instruction, index));
            }

            return operands;
        }

        std::vector<machine_register> get_results(lowering_context &context, const instruction &instruction) {
            std::vector<machine_register> results;

            for (size_t index = 0; index < instruction.result_count; index++) {
                results.push_back(context.get_result(instruction, index));
            }

            return results;
        }
    }

    void call_lowering::lower(lowering_context &context, const instruction &instruction) {
        const auto &code = context.code;
        const auto &program = context.program.program;
        const auto results = get_results(context, instruction);

        switch (instruction.operation) {
            case opcode::call:
                code.functions.call(context.program.functions[instruction.reference], parameter_passing::pass_arguments(code, program.functions[instruction.reference].signature, get_operands(context, instruction, 0)), results);
                break;
            case opcode::call_address: {
                const auto &signature = program.signatures[instruction.reference];
                //the first operand is the address
                code.functions.call_address(context.get_operand(instruction, 0), parameter_passing::get_machine_signature(signature), parameter_passing::pass_arguments(code, signature, get_operands(context, instruction, 1)), results);
                break;
            }
            case opcode::call_external: {
                const auto &target = context.program.targets[instruction.reference];

                if (const auto *const c_function = std::get_if<c_target>(&target)) {
                    c_call_lowering::lower(context, instruction, *c_function);
                } else {
                    host_call_lowering::lower(context, instruction);
                }

                break;
            }
            case opcode::call_runtime:
                runtime_call_lowering::lower(context, instruction);
                break;
            default:
                throw backend_exception("The instruction belongs to another domain.");
        }

        const auto label = code.control.create_label();
        code.control.place_label(label);
        context.program.positions.add(label, context.get_position(instruction));
    }
} // shade
