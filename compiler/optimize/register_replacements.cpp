//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "register_replacements.hpp"

namespace shade {
    register_replacements::register_replacements(const size_t register_count) : p_values(register_count) {
        for (size_t index = 0; index < register_count; ++index) {
            p_values[index] = create_number<register_number>(index);
        }
    }

    void register_replacements::add(const register_number value, const register_number new_value) {
        p_values[get_index(value)] = new_value;
        p_is_empty = false;
    }

    register_number register_replacements::get(register_number value) const {
        //a register that was added later is never replaced
        while (get_index(value) < p_values.size() && p_values[get_index(value)] != value) {
            value = p_values[get_index(value)];
        }

        return value;
    }

    void register_replacements::apply(bytecode_function &function) const {
        if (p_is_empty) {
            return;
        }

        for (auto &operand : function.operands) {
            operand = get(operand);
        }
    }
} // shade
