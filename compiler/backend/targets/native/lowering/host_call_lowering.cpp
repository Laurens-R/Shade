//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "host_call_lowering.hpp"

#include <algorithm>
#include <cstddef>

#include "host_call_adapter.hpp"

namespace shade {
    uint32_t host_call_lowering::get_slot_size(const bytecode_program &program, const instruction &instruction) {
        const size_t end_of_arguments = instruction.operand_count * sizeof(uint64_t);
        //the address of the result needs a place, also if there is no result
        const size_t end_of_results = host_call_adapter::get_result_offset(program.external_functions[instruction.reference].signature) + std::max<size_t>(instruction.result_count, 1) * sizeof(uint64_t);

        //a C function that does not exist is called here too, and can have variable arguments
        return static_cast<uint32_t>(std::max(end_of_arguments, end_of_results));
    }

    void host_call_lowering::create_place(lowering_context &context, const uint32_t size) {
        if (size > 0) {
            context.host_calls = host_call_place{
                .slot = context.code.functions.create_slot(size, alignof(uint64_t)),
                .address = context.code.values.create_register(machine_type::i64),
                .must_end = context.code.values.create_register(machine_type::i32)
            };
        }
    }

    void host_call_lowering::lower(lowering_context &context, const instruction &instruction) {
        const auto &code = context.code;
        const auto &signature = context.program.program.external_functions[instruction.reference].signature;
        const auto &[slot, address, must_end] = context.host_calls.value();

        code.values.slot_address(address, slot);

        for (size_t index = 0; index < instruction.operand_count; index++) {
            code.values.store(address, static_cast<int64_t>(index * sizeof(uint64_t)), context.get_operand(instruction, index));
        }

        if (context.program.program.is_test_build && context.function.reports_at_caller) {
            code.functions.store_return_address();
        }

        code.functions.call(context.program.host_calls.get_adapter(instruction.reference), {address}, {must_end});
        code.control.jump_if_true(must_end, context.add_failure(instruction, execution_error_kind::external_function_failed));

        for (size_t index = 0; index < instruction.result_count; index++) {
            const size_t offset = host_call_adapter::get_result_offset(signature) + index * sizeof(uint64_t);
            code.values.load_slot(context.get_result(instruction, index), slot, static_cast<uint32_t>(offset));
        }
    }
} // shade
