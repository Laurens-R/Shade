//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../float_operations.hpp"

#include <cstdint>

#include <asmjit/x86.h>

#include "../machine_state.hpp"
#include "../processor_registers.hpp"
#include "../value_operations.hpp"
#include "float_instruction_set.hpp"

namespace shade {
    namespace {
        void calculate(machine_state &state, const float_instruction &instruction, const machine_register result, const machine_register left, const machine_register right) {
            float_instruction_set(state).calculate(instruction, result.type, processor_registers::get_float(result), processor_registers::get_float(left), processor_registers::get_float(right));
        }
    }

    void float_operations::add(const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, float_instructions::add, result, left, right);
    }

    void float_operations::subtract(const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, float_instructions::subtract, result, left, right);
    }

    void float_operations::multiply(const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, float_instructions::multiply, result, left, right);
    }

    void float_operations::divide(const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, float_instructions::divide, result, left, right);
    }

    void float_operations::negate(const machine_register result, const machine_register value) const {
        const value_operations values(p_state);
        const auto sign = values.create_register(result.type);

        values.constant(sign, uint64_t{1} << (get_bit_count(result.type) - 1));
        calculate(p_state, float_instructions::bitwise_xor, sign, sign, value);
        values.copy(result, sign);
    }
} // shade
