//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "runtime_call_lowering.hpp"

#include <cstddef>
#include <vector>

#include <shared/bytecode/runtime_function.hpp>
#include <shared/bytecode/source_origin.hpp>

#include "runtime_call_adapter.hpp"

namespace shade {
    void runtime_call_lowering::lower(lowering_context &context, const instruction &instruction) {
        const auto function = static_cast<runtime_function>(instruction.reference);
        std::vector<machine_register> arguments;
        std::vector<machine_register> results;

        for (size_t index = 0; index < instruction.operand_count; index++) {
            arguments.push_back(context.get_operand(instruction, index));
        }

        if (stores_position(function)) {
            arguments.push_back(context.create_constant(machine_type::i64, source_origin::pack(context.get_position(instruction))));
        }

        if (instruction.result_count > 0) {
            results.push_back(context.get_result(instruction));
        }

        context.code.functions.call(context.program.runtime_calls.get_adapter(function), arguments, results);
    }
} // shade
