//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "memory_places.hpp"

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/opcode.hpp>

namespace shade {
    memory_places::memory_places(const bytecode_function &function, const register_definitions &definitions) : p_function(function), p_definitions(definitions) {
    }

    memory_place memory_places::get_place(const register_number address, const uint64_t offset, const std::optional<uint64_t> size) const {
        memory_place place = {.start = address, .address = address, .offset = offset, .size = size};
        const auto *definition = p_definitions.get(address);

        while (definition != nullptr && definition->operation == opcode::offset_address) {
            place.offset += definition->fixed_value;
            place.start = p_function.get_operands(*definition)[0];
            definition = p_definitions.get(place.start);
        }

        place.base = p_definitions.get_base_address(place.start);

        return place;
    }

    std::optional<uint64_t> memory_places::find_size(const instruction &instruction) const {
        const auto *const size = p_definitions.get(p_function.get_operands(instruction).back());

        return size != nullptr && size->operation == opcode::constant ? std::optional(size->fixed_value) : std::nullopt;
    }

    memory_place memory_places::get_read_place(const instruction &instruction) const {
        const auto operands = p_function.get_operands(instruction);

        if (instruction.operation == opcode::copy_memory) {
            return get_place(operands[1], 0, find_size(instruction));
        }

        return get_place(operands[0], instruction.fixed_value, get_size(instruction.type));
    }

    memory_place memory_places::get_written_place(const instruction &instruction) const {
        const auto address = p_function.get_operands(instruction)[0];

        if (instruction.operation == opcode::store) {
            return get_place(address, instruction.fixed_value, get_size(instruction.type));
        }

        return get_place(address, 0, find_size(instruction));
    }

    bool memory_places::are_separate(const register_number first_base, const register_number second_base) const {
        const auto *const first = p_definitions.get(first_base);
        const auto *const second = p_definitions.get(second_base);

        const auto has_own_memory = [](const instruction *const definition) {
            return definition != nullptr && (definition->operation == opcode::slot_address || definition->operation == opcode::variable_address || definition->operation == opcode::data_address);
        };

        return has_own_memory(first) && has_own_memory(second) && (first->operation != second->operation || first->reference != second->reference);
    }

    bool memory_places::can_overlap(const memory_place &first, const memory_place &second) const {
        if (first.base != second.base) {
            return !are_separate(first.base, second.base);
        }

        if (!first.has_known_distance() || !second.has_known_distance() || !first.size || !second.size) {
            return true;
        }

        //also correct if an offset is in front of the base, and therefore a very large number
        return first.offset - second.offset < *second.size || second.offset - first.offset < *first.size;
    }
} // shade
