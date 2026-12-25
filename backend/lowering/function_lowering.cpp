//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "function_lowering.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>

#include <shared/limits.hpp>

#include "../leave_reason.hpp"
#include "block_end_lowering.hpp"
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
                return {.reason = leave_reason::get_reason_at_caller(execution_error_kind::calls_too_deep), .size = 0, .always_fails = true};
            }
        }

        return {.reason = leave_reason::get_reason_at_caller(execution_error_kind::calls_too_deep), .size = static_cast<uint32_t>(size) + call_slots.get_total(), .always_fails = false};
    }

    void function_lowering::set_parameters(lowering_context &context, const std::vector<machine_register> &parameters) {
        const auto &block_parameters = context.function.blocks.front().parameters;

        for (size_t index = 0; index < parameters.size(); index++) {
            context.set_register(block_parameters[index], parameters[index]);
        }
    }

    void function_lowering::create_slots(lowering_context &context) {
        for (const auto &slot : context.function.slots) {
            //a slot without a size still needs an address
            const auto size = std::max(static_cast<uint32_t>(slot.size), uint32_t{1});
            context.slots.push_back(context.code.functions.create_slot(size, static_cast<uint32_t>(slot.alignment)));
        }
    }

    void function_lowering::lower_block(lowering_context &context, const bytecode_block &block) {
        context.joined_comparison = block_end_lowering::find_joined_comparison(context, block);

        for (const auto &instruction : block.instructions) {
            if (&instruction != context.joined_comparison) {
                instruction_lowering::lower(context, instruction);
                context.finish_instruction(instruction);
            }
        }

        if (context.joined_comparison != nullptr) {
            context.finish_instruction(*context.joined_comparison);
        }
    }

    void function_lowering::lower_blocks(lowering_context &context) {
        const auto &blocks = context.function.blocks;
        std::vector<block_number> reachable_blocks;

        for (size_t index = 0; index < blocks.size(); index++) {
            context.blocks.push_back(context.code.control.create_label());

            if (const auto block = create_number<block_number>(index); context.reachable.contains(block)) {
                reachable_blocks.push_back(block);
            }
        }

        for (size_t index = 0; index < reachable_blocks.size(); index++) {
            const size_t block_index = get_index(reachable_blocks[index]);
            context.next_block = index + 1 < reachable_blocks.size() ? std::optional(reachable_blocks[index + 1]) : std::nullopt;
            context.code.control.place_label(context.blocks[block_index]);
            lower_block(context, blocks[block_index]);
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
            set_parameters(context, parameter_passing::receive_parameters(code, function.signature, parameters));
            create_slots(context);
            host_call_lowering::create_place(context, call_slots.host_calls);
            lower_blocks(context);

            if (function.reports_at_caller) {
                context.failures.lower_at_caller(code);
            } else {
                context.failures.lower(code, program.failure_positions);
            }
        }

        code.functions.end_function();
    }
} // shade
