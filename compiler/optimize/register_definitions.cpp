//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "register_definitions.hpp"

#include <cstddef>

#include <shared/bytecode/opcode.hpp>

namespace shade {
    register_definitions::register_definitions(const bytecode_function &function) : p_function(function), p_instructions(function.register_types.size(), nullptr) {
        for (const auto &block : function.blocks) {
            for (const auto &instruction : block.instructions) {
                for (size_t index = 0; index < instruction.result_count; ++index) {
                    p_instructions[get_index(instruction.result) + index] = &instruction;
                }
            }
        }
    }

    const instruction *register_definitions::get(const register_number value) const {
        return get_index(value) < p_instructions.size() ? p_instructions[get_index(value)] : nullptr;
    }

    register_number register_definitions::get_base_address(register_number address) const {
        const auto *definition = get(address);

        while (definition != nullptr && (definition->operation == opcode::offset_address || definition->operation == opcode::element_address)) {
            address = p_function.get_operands(*definition)[0];
            definition = get(address);
        }

        return address;
    }
} // shade
