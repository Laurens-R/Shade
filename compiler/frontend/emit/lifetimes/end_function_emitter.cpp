//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "end_function_emitter.hpp"

#include <string>
#include <utility>

#include <shared/bytecode/function_builder.hpp>

#include "../function_context.hpp"
#include "../program_context.hpp"

namespace shade {
    void end_function_emitter::emit(bytecode_program &program, const program_context &program_parts, std::vector<released_value> values) {
        if (values.empty()) {
            return;
        }

        const auto number = function_builder::add_function(program, std::string(function_name), {});
        program.end_function = number;
        function_context context(program, number, program_parts, nullptr);
        context.scopes.open_program(std::move(values));
        context.scopes.close();
        context.builder.block_ends.return_values();
        context.builder.finish();
    }
} // shade
