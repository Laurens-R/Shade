//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "register_pool.hpp"

namespace shade {
    machine_register register_pool::take(const machine_code &code, const machine_type type) {
        auto &registers = p_registers[static_cast<size_t>(type)];

        if (registers.empty()) {
            return code.values.create_register(type);
        }

        const auto value = registers.back();
        registers.pop_back();

        return value;
    }

    void register_pool::give_back(const machine_register value) {
        p_registers[static_cast<size_t>(value.type)].push_back(value);
    }
} // shade
