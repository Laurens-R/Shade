//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "function_lowering.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include <shared/bytecode/block_dominance.hpp>
#include <shared/limits.hpp>

#include "../leave_reason.hpp"
#include "host_call_lowering.hpp"
#include "instruction_lowering.hpp"
#include "parameter_passing.hpp"
#include "register_types.hpp"

namespace shade {
    stack_check function_lowering::get_stack_check(const bytecode_function &function, const call_slot_sizes &call_slots) {
        uint64_t size = 0;

        for (const auto &slot : function.slots) {
            //stops at the maximum, because the sum of very large slots does not have to fit
            size += std::min<uint64_t>(slot.size, limits::maximum_slots_size) + slot.alignment;

            if (size > limits::maximum_slots_size) {
                return {.reason = leave_reason::get_reason(execution_error_kind::calls_too_deep), .size = 0, .always_fails = true};
            }
        }

        return {.reason = leave_reason::get_reason(execution_error_kind::calls_too_deep), .size = static_cast<uint32_t>(size) + call_slots.get_total(), .always_fails = false};
    }

    void function_lowering::create_registers(lowering_context &context, const std::vector<machine_register> &parameters) {
        const auto &function = context.function;
        const auto &block_parameters = function.blocks.front().parameters;

        for (const auto type : function.register_types) {
            context.registers.push_back(context.code.values.create_register(get_machine_type(type)));
        }

        for (size_t index = 0; index < parameters.size(); index++) {
            context.registers[get_index(block_parameters[index])] = parameters[index];
        }
    }

    void function_lowering::create_slots(lowering_context &context) {
        for (const auto &slot : context.function.slots) {
            //a slot without a size still needs an address
            const auto size = std::max(static_cast<uint32_t>(slot.size), uint32_t{1});
            context.slots.push_back(context.code.functions.create_slot(size, static_cast<uint32_t>(slot.alignment)));
        }
    }

    void function_lowering::lower_blocks(lowering_context &context) {
        const auto &blocks = context.function.blocks;
        const block_dominance dominance(context.function);

        for (size_t index = 0; index < blocks.size(); index++) {
            context.blocks.push_back(context.code.control.create_label());
        }

        for (size_t index = 0; index < blocks.size(); index++) {
            if (!dominance.is_reachable(create_number<block_number>(index))) {
                continue;
            }

            context.code.control.place_label(context.blocks[index]);

            for (const auto &instruction : blocks[index].instructions) {
                instruction_lowering::lower(context, instruction);
            }
        }
    }

    void function_lowering::lower(const program_lowering_context &program, const function_number number) {
        const auto &function = program.program.functions[get_index(number)];
        const auto &code = program.code;
        const auto call_slots = call_slot_sizes::create(program, function);
        const auto check = get_stack_check(function, call_slots);
        const auto parameters = code.functions.begin_function(program.functions[get_index(number)], check, reinterpret_cast<uint64_t>(&program.origins[get_index(number)]));

        if (check.always_fails) {
            code.functions.return_values({});
        } else {
            lowering_context context(program, function);
            create_registers(context, parameter_passing::receive_parameters(code, function.signature, parameters));
            create_slots(context);
            host_call_lowering::create_place(context, call_slots.host_calls);
            lower_blocks(context);
            context.failures.lower(code, program.failure_positions);
        }

        code.functions.end_function();
    }
} // shade
