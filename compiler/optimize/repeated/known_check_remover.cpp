//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "known_check_remover.hpp"

#include <cstdint>
#include <optional>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/opcode.hpp>

namespace shade {
    namespace {
        bool is_never_null(const instruction *const address) {
            if (address == nullptr) {
                return false;
            }

            switch (address->operation) {
                case opcode::slot_address:
                case opcode::variable_address:
                case opcode::data_address:
                case opcode::function_address:
                    return true;
                default:
                    return false;
            }
        }
    }

    bool known_check_remover::can_remove(const bytecode_function &function, const register_definitions &definitions, const instruction &instruction) {
        const auto operands = function.get_operands(instruction);

        const auto find_constant = [&](const register_number value) {
            const auto *const definition = definitions.get(value);

            return definition != nullptr && definition->operation == opcode::constant ? std::optional(definition->fixed_value) : std::nullopt;
        };

        switch (instruction.operation) {
            case opcode::check_null:
                return is_never_null(definitions.get(definitions.get_base_address(operands[0])));
            case opcode::check_bounds: {
                const auto index = find_constant(operands[0]);
                const auto length = find_constant(operands[1]);

                return index && length && *index < *length;
            }
            case opcode::check_divisor:
            case opcode::check:
                return find_constant(operands[0]).value_or(0) != 0;
            default:
                return false;
        }
    }
} // shade
