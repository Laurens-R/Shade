//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "c_call_operations.hpp"

#include <cstddef>

#include <shared/limits.hpp>

#include "../../../backend_exception.hpp"
#include "conversion_operations.hpp"
#include "processor_registers.hpp"

namespace shade {
    c_call_operations::c_call_operations(machine_state &state) : p_state(state) {
    }

    void c_call_operations::check_argument_count(const c_call_signature &signature) {
        size_t count = signature.result_structure ? limits::c_struct_value_count : 0;

        for (const auto &parameter : signature.parameters) {
            count += parameter.structure ? limits::c_struct_value_count : 1;
        }

        if (count > limits::maximum_c_value_count) {
            throw backend_exception("A call to a C function has too many arguments.");
        }
    }

    machine_register c_call_operations::extend_small_integer(const c_call_parameter &parameter, const machine_register argument) const {
        if (is_floating_point(parameter.type) || get_bit_count(parameter.type) >= 32) {
            return argument;
        }

        const conversion_operations conversions(p_state);
        const auto extended = processor_registers::create(p_state, machine_type::i32);

        if (parameter.is_signed) {
            conversions.extend_signed(extended, argument);
        } else {
            conversions.extend_unsigned(extended, argument);
        }

        return extended;
    }
} // shade
