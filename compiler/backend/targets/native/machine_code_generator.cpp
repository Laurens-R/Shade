//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "machine_code_generator.hpp"

#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

#include <shared/bytecode/simd_usage.hpp>

#include "../../backend_exception.hpp"
#include "lowering/entry_lowering.hpp"
#include "lowering/function_lowering.hpp"
#include "lowering/host_call_adapter.hpp"
#include "lowering/parameter_passing.hpp"
#include "lowering/runtime_call_adapter.hpp"
#include "machine/machine_code.hpp"

namespace shade {
    std::unique_ptr<machine_program> machine_code_generator::generate(const bytecode_program &program, const std::vector<external_target> &targets, void *const owner, const runtime_function_table &runtime_functions) {
        if (targets.size() != program.external_functions.size()) {
            throw backend_exception("The number of targets is not that of the external functions.");
        }

        auto state = std::make_unique<execution_state>();
        program_memory memory(program);
        machine_code code(*state, simd_usage::uses_simd(program));
        call_positions positions;
        std::vector<bytecode_position> failure_positions;
        std::vector<machine_function> functions;
        //the code contains the addresses of the elements, which stay the same if the list is moved
        std::vector<function_origin> origins;

        for (size_t index = 0; index < program.functions.size(); index++) {
            origins.push_back({.owner = owner, .function = create_number<function_number>(index)});
        }

        //all functions exist before the first one is lowered, so that they can call each other
        for (const auto &function : program.functions) {
            functions.push_back(code.functions.create_function(parameter_passing::get_machine_signature(function.signature)));
        }

        host_call_adapter host_calls(program, targets, code);
        runtime_call_adapter runtime_calls(runtime_functions, code);
        const program_lowering_context context{.program = program, .memory = memory, .functions = functions, .targets = targets, .origins = origins, .code = code, .positions = positions, .failure_positions = failure_positions, .host_calls = host_calls, .runtime_calls = runtime_calls};
        entry_lowering entries(context);
        std::vector<std::optional<machine_function>> function_entries;

        for (size_t index = 0; index < program.functions.size(); index++) {
            function_lowering::lower(context, create_number<function_number>(index));
            function_entries.push_back(entries.find_entry(program.functions[index].signature));
        }

        host_calls.lower();
        runtime_calls.lower();
        auto executable = code.finish();
        positions.place(code);
        std::vector<function_addresses> addresses;

        for (size_t index = 0; index < functions.size(); index++) {
            const auto &signature = program.functions[index].signature;
            addresses.push_back({.function = code.get_address(functions[index]), .entry = function_entries[index] ? std::optional(code.get_address(*function_entries[index])) : std::nullopt, .parameter_count = signature.parameters.size(), .has_object = signature.has_object, .result_count = signature.results.size()});
        }

        return std::make_unique<machine_program>(machine_program_parts{.state = std::move(state), .memory = std::move(memory), .code = std::move(executable), .positions = std::move(positions), .failure_positions = std::move(failure_positions), .functions = std::move(addresses), .origins = std::move(origins)});
    }
} // shade
