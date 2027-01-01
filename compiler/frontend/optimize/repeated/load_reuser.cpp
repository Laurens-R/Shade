//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "load_reuser.hpp"

#include <algorithm>

#include <shared/bytecode/instruction_effect.hpp>
#include <shared/bytecode/opcode.hpp>
#include <shared/limits.hpp>

#include "../instruction_effects.hpp"

namespace shade {
    load_reuser::load_reuser(const bytecode_function &function, const register_definitions &definitions) : p_function(function), p_places(function, definitions) {
        p_values.reserve(limits::maximum_remembered_values);
    }

    void load_reuser::forget(const memory_place &place) {
        std::erase_if(p_values, [&](const known_value &value) {
            return p_places.can_overlap(value.place, place);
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
            forget(p_places.get_written_place(instruction));
            return std::nullopt;
        }

        if (instruction.operation == opcode::store) {
            const auto place = p_places.get_written_place(instruction);
            forget(place);
            remember({.place = place, .type = instruction.type, .value = p_function.get_operands(instruction)[1]});
            return std::nullopt;
        }

        //the runtime functions that only read
        if (instruction.operation != opcode::load) {
            return std::nullopt;
        }

        const auto place = p_places.get_read_place(instruction);

        const auto value = std::ranges::find_if(p_values, [&](const known_value &known) {
            const bool is_same_place = place.has_known_distance() ? known.place.start == place.start : known.place.address == place.address;

            return is_same_place && known.place.offset == place.offset && known.type == instruction.type;
        });

        if (value != p_values.end()) {
            return value->value;
        }

        remember({.place = place, .type = instruction.type, .value = instruction.result});

        return std::nullopt;
    }
} // shade
