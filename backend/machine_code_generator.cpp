//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "machine_code_generator.hpp"

#include <cstddef>
#include <utility>
#include <vector>

#include "lowering/entry_lowering.hpp"
#include "lowering/function_lowering.hpp"
#include "lowering/parameter_passing.hpp"
#include "machine/machine_code.hpp"

namespace shade {
    std::unique_ptr<machine_program> machine_code_generator::generate(const bytecode_program &program) {
        auto state = std::make_unique<execution_state>();
        program_memory memory(program);
        machine_code code(*state);
        call_positions positions;
        std::vector<machine_function> functions;

        //all functions exist before the first one is lowered, so that they can call each other
        for (const auto &function : program.functions) {
            functions.push_back(code.functions.create_function(parameter_passing::get_machine_signature(function.signature)));
        }

        const program_lowering_context context{.program = program, .memory = memory, .functions = functions, .code = code, .positions = positions};
        entry_lowering entries(context);
        std::vector<machine_function> function_entries;

        for (size_t index = 0; index < program.functions.size(); index++) {
            function_lowering::lower(context, create_number<function_number>(index));
            function_entries.push_back(entries.get_entry(program.functions[index].signature));
        }

        auto executable = code.finish();
        positions.place(code);
        std::vector<function_addresses> addresses;

        for (size_t index = 0; index < functions.size(); index++) {
            const auto &signature = program.functions[index].signature;
            addresses.push_back({.function = code.get_address(functions[index]), .entry = code.get_address(function_entries[index]), .parameter_count = signature.parameters.size(), .result_count = signature.results.size()});
        }

        return std::make_unique<machine_program>(machine_program_parts{.state = std::move(state), .memory = std::move(memory), .code = std::move(executable), .positions = std::move(positions), .functions = std::move(addresses)});
    }
} // shade
