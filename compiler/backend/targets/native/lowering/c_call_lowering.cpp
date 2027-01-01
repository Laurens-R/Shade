//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "c_call_lowering.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <shared/bytecode/c_type.hpp>
#include <shared/bytecode/c_value_type.hpp>
#include <shared/limits.hpp>

#include "register_types.hpp"

namespace shade {
    namespace {
        c_call_struct create_struct(const c_struct &structure) {
            //a larger struct never fits in registers or on the stack, so its exact size does not matter. This is still a multiple of every alignment.
            constexpr size_t largest_size = limits::maximum_slots_size + limits::maximum_external_alignment;
            c_call_struct result{.size = static_cast<uint32_t>(std::min<size_t>(structure.size, largest_size)), .alignment = static_cast<uint32_t>(structure.alignment)};

            if (structure.floating_point_type) {
                result.floating_point_type = get_machine_type(get_register_type(*structure.floating_point_type));
            }

            return result;
        }

        c_call_parameter create_parameter(const c_value_type &type) {
            c_call_parameter parameter{.type = get_machine_type(get_register_type(type.type)), .is_signed = is_signed_integer(type.type)};

            if (type.is_struct()) {
                parameter.structure = create_struct(type.structure);
            }

            return parameter;
        }
    }

    c_call_signature c_call_lowering::create_signature(const bytecode_program &program, const bytecode_function &function, const instruction &instruction) {
        const auto &c_signature = program.external_functions[instruction.reference].c_signature;
        const auto &parameters = c_signature.parameters;
        c_call_signature signature;

        if (c_signature.has_result_in_memory()) {
            signature.result_structure = create_struct(c_signature.result->structure);
        } else if (c_signature.result) {
            signature.result = get_machine_type(get_register_type(c_signature.result->type));
        }

        //the first operand is then the address for the result
        const size_t argument_count = instruction.operand_count - (signature.result_structure ? 1 : 0);

        for (size_t index = 0; index < argument_count; index++) {
            const bool is_variable = index >= parameters.size();
            signature.parameters.push_back(create_parameter(is_variable ? function.variable_argument_types[instruction.fixed_value + index - parameters.size()] : parameters[index]));
        }

        if (c_signature.has_variable_arguments) {
            signature.first_variable_argument = parameters.size();
        }

        return signature;
    }

    void c_call_lowering::lower(lowering_context &context, const instruction &instruction, const c_target &target) {
        const auto signature = create_signature(context.program.program, context.function, instruction);
        const size_t first_argument = signature.result_structure ? 1 : 0;
        std::vector<machine_register> arguments;
        std::optional<machine_register> result;

        if (signature.result_structure) {
            result = context.get_operand(instruction, 0);
        } else if (instruction.result_count > 0) {
            result = context.get_result(instruction);
        }

        for (size_t index = first_argument; index < instruction.operand_count; index++) {
            arguments.push_back(context.get_operand(instruction, index));
        }

        context.code.c_calls.call_c(context.create_constant(machine_type::i64, target.address), signature, arguments, result);
    }
} // shade
