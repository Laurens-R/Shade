//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "float_operations.hpp"

#include <cmath>
#include <cstdint>

#include "function_operations.hpp"
#include "machine_state.hpp"
#include "value_operations.hpp"

namespace shade {
    float_operations::float_operations(machine_state &state) : p_state(state) {
    }

    void float_operations::remainder(const machine_register result, const machine_register left, const machine_register right) const {
        float (*const remainder_of_f32)(float, float) = std::fmod;
        double (*const remainder_of_f64)(double, double) = std::fmod;
        const value_operations values(p_state);
        const function_operations functions(p_state);
        const auto address = values.create_register(machine_type::i64);

        values.constant(address, result.type == machine_type::f32 ? reinterpret_cast<uint64_t>(remainder_of_f32) : reinterpret_cast<uint64_t>(remainder_of_f64));
        functions.call_address(address, {.parameters = {left.type, right.type}, .results = {result.type}}, {left, right}, {result});
    }
} // shade
