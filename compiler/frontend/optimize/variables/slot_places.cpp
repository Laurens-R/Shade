//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "slot_places.hpp"

#include <shared/bytecode/block_targets.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/opcode.hpp>

namespace shade {
    slot_places::slot_places(const bytecode_function &function, const register_definitions &definitions) : p_function(function), p_definitions(definitions) {
    }

    std::optional<uint64_t> slot_places::find_constant(const register_number value) const {
        const auto *const definition = p_definitions.get(value);

        return definition != nullptr && definition->operation == opcode::constant ? std::optional(definition->fixed_value) : std::nullopt;
    }

    std::optional<slot_range> slot_places::find(const register_number address, const uint64_t distance, const uint64_t size) const {
        uint64_t offset = distance;
        const auto *definition = p_definitions.get(address);

        while (definition != nullptr && definition->operation != opcode::slot_address) {
            const auto operands = p_function.get_operands(*definition);

            if (definition->operation == opcode::offset_address) {
                offset += definition->fixed_value;
            } else if (definition->operation == opcode::element_address) {
                const auto index = find_constant(operands[1]);

                if (!index) {
                    return std::nullopt;
                }

                offset += *index * definition->fixed_value;
            } else {
                return std::nullopt;
            }

            definition = p_definitions.get(operands[0]);
        }

        if (definition == nullptr) {
            return std::nullopt;
        }

        return slot_range{.slot = definition->reference, .offset = offset, .size = size};
    }

    bool slot_places::is_inside_slot(const slot_range &place) const {
        const auto slot_size = p_function.slots[place.slot].size;

        return place.size <= slot_size && place.offset <= slot_size - place.size;
    }

    bool slot_places::is_followed(const instruction &instruction, const size_t operand_index, const bool allows_copies) const {
        const auto operands = p_function.get_operands(instruction);

        switch (instruction.operation) {
            case opcode::load:
            case opcode::store:
            case opcode::offset_address:
                return operand_index == 0;
            case opcode::clear_memory:
            case opcode::element_address:
                return operand_index == 0 && find_constant(operands[1]).has_value();
            case opcode::copy_memory:
                return allows_copies && find_constant(operands[2]).has_value();
            default:
                return false;
        }
    }

    std::vector<bool> slot_places::find_separate_slots(const bool allows_copies) const {
        std::vector<bool> is_separate(p_function.slots.size(), true);

        const auto is_address = [this](const register_number value) {
            return p_function.register_types[get_index(value)] == bytecode_type::address;
        };

        const auto keep_slot_of = [this, &is_separate](const register_number address) {
            const auto *const definition = p_definitions.get(p_definitions.get_base_address(address));

            if (definition != nullptr && definition->operation == opcode::slot_address) {
                is_separate[definition->reference] = false;
            }
        };

        for (const auto &block : p_function.blocks) {
            for (const auto &instruction : block.instructions) {
                const auto operands = p_function.get_operands(instruction);

                for (size_t index = 0; index < operands.size(); ++index) {
                    if (is_address(operands[index]) && !is_followed(instruction, index, allows_copies)) {
                        keep_slot_of(operands[index]);
                    }
                }

                for (const auto &target : get_targets(p_function, instruction)) {
                    for (const auto argument : p_function.get_arguments(target)) {
                        if (is_address(argument)) {
                            keep_slot_of(argument);
                        }
                    }
                }
            }
        }

        return is_separate;
    }
} // shade
