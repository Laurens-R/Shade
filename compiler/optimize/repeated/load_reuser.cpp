//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "load_reuser.hpp"

#include <algorithm>
#include <limits>

#include <shared/bytecode/instruction_effect.hpp>
#include <shared/bytecode/opcode.hpp>
#include <shared/limits.hpp>

#include "../instruction_effects.hpp"

namespace shade {
    load_reuser::load_reuser(const bytecode_function &function, const register_definitions &definitions) : p_function(function), p_definitions(definitions) {
        p_values.reserve(limits::maximum_remembered_values);
    }

    load_reuser::memory_place load_reuser::get_place(const register_number address, const uint64_t offset, const uint64_t size) const {
        memory_place place = {.base = address, .address = address, .offset = offset, .size = size};
        const auto *definition = p_definitions.get(address);

        while (definition != nullptr && (definition->operation == opcode::offset_address || definition->operation == opcode::element_address)) {
            if (definition->operation == opcode::element_address) {
                place.is_known = false;
                place.offset = offset;
            } else if (place.is_known) {
                place.offset += definition->fixed_value;
            }

            place.base = p_function.get_operands(*definition)[0];
            definition = p_definitions.get(place.base);
        }

        return place;
    }

    load_reuser::memory_place load_reuser::get_written_place(const instruction &instruction) const {
        const auto operands = p_function.get_operands(instruction);
        const auto *const size = p_definitions.get(operands.back());

        if (size != nullptr && size->operation == opcode::constant) {
            return get_place(operands[0], 0, size->fixed_value);
        }

        auto place = get_place(operands[0], 0, 0);
        place.is_known = false;

        return place;
    }

    bool load_reuser::are_separate(const register_number first_base, const register_number second_base) const {
        const auto *const first = p_definitions.get(first_base);
        const auto *const second = p_definitions.get(second_base);

        const auto has_own_memory = [](const instruction *const definition) {
            return definition != nullptr && (definition->operation == opcode::slot_address || definition->operation == opcode::variable_address || definition->operation == opcode::data_address);
        };

        return has_own_memory(first) && has_own_memory(second) && (first->operation != second->operation || first->reference != second->reference);
    }

    bool load_reuser::can_overlap(const memory_place &first, const memory_place &second) const {
        if (first.base != second.base) {
            return !are_separate(first.base, second.base);
        }

        if (!first.is_known || !second.is_known) {
            return true;
        }

        //also correct if an offset is in front of the base, and therefore a very large number
        return first.offset - second.offset < second.size || second.offset - first.offset < first.size;
    }

    void load_reuser::forget(const memory_place &place) {
        std::erase_if(p_values, [&](const known_value &value) {
            return can_overlap(value.place, place);
        });
    }

    void load_reuser::remember(const known_value &value) {
        //each write is compared with all of them, so their number is limited
        if (p_values.size() == limits::maximum_remembered_values) {
            p_values.erase(p_values.begin());
        }

        p_values.push_back(value);
    }

    void load_reuser::forget_all() {
        p_values.clear();
    }

    std::optional<register_number> load_reuser::find_value(const instruction &instruction) {
        switch (get_effect(instruction)) {
            case instruction_effect::calls:
                forget_all();
                return std::nullopt;
            case instruction_effect::reads_memory:
            case instruction_effect::writes_memory:
                break;
            default:
                return std::nullopt;
        }

        if (instruction.operation == opcode::copy_memory || instruction.operation == opcode::clear_memory) {
            forget(get_written_place(instruction));
            return std::nullopt;
        }

        if (instruction.operation == opcode::store) {
            const auto operands = p_function.get_operands(instruction);
            const auto place = get_place(operands[0], instruction.fixed_value, get_size(instruction.type));
            forget(place);
            remember({.place = place, .type = instruction.type, .value = operands[1]});
            return std::nullopt;
        }

        //the runtime functions that only read
        if (instruction.operation != opcode::load) {
            return std::nullopt;
        }

        const auto place = get_place(p_function.get_operands(instruction)[0], instruction.fixed_value, get_size(instruction.type));

        const auto value = std::ranges::find_if(p_values, [&](const known_value &known) {
            const bool is_same_place = place.is_known ? known.place.is_known && known.place.base == place.base : !known.place.is_known && known.place.address == place.address;

            return is_same_place && known.place.offset == place.offset && known.type == instruction.type;
        });

        if (value != p_values.end()) {
            return value->value;
        }

        remember({.place = place, .type = instruction.type, .value = instruction.result});

        return std::nullopt;
    }
} // shade
