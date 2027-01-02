//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "unused_variable_remover.hpp"

#include <algorithm>
#include <cstddef>

#include <shared/bytecode/bytecode_block.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/opcode.hpp>

#include "../register_definitions.hpp"
#include "read_places.hpp"

namespace shade {
    namespace {
        bool uses_variables(const bytecode_function &function) {
            return std::ranges::any_of(function.blocks, [](const bytecode_block &block) {
                return std::ranges::contains(block.instructions, opcode::variable_address, &instruction::operation);
            });
        }
    }

    std::vector<function_number> unused_variable_remover::run(bytecode_program &program) {
        std::vector<function_number> using_functions;
        read_places variables(opcode::variable_address, program.module_variables.size());

        for (size_t index = 0; index < program.functions.size(); ++index) {
            if (const auto &function = program.functions[index]; uses_variables(function)) {
                using_functions.push_back(create_number<function_number>(index));
                variables.add_reads(function, register_definitions(function));
            }
        }

        std::vector<function_number> changed_functions;

        if (!variables.has_unread_place()) {
            return changed_functions;
        }

        for (const auto number : using_functions) {
            auto &function = program.functions[get_index(number)];

            if (variables.remove_writes(function, register_definitions(function))) {
                changed_functions.push_back(number);
            }
        }

        return changed_functions;
    }
} // shade
