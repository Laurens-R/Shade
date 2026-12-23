//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../float_operations.hpp"

#include <asmjit/a64.h>

#include "../machine_state.hpp"
#include "../processor_registers.hpp"

namespace shade {
    void float_operations::add(const machine_register result, const machine_register left, const machine_register right) const {
        p_state.compiler.fadd(processor_registers::get_float(result), processor_registers::get_float(left), processor_registers::get_float(right));
    }

    void float_operations::subtract(const machine_register result, const machine_register left, const machine_register right) const {
        p_state.compiler.fsub(processor_registers::get_float(result), processor_registers::get_float(left), processor_registers::get_float(right));
    }

    void float_operations::multiply(const machine_register result, const machine_register left, const machine_register right) const {
        p_state.compiler.fmul(processor_registers::get_float(result), processor_registers::get_float(left), processor_registers::get_float(right));
    }

    void float_operations::divide(const machine_register result, const machine_register left, const machine_register right) const {
        p_state.compiler.fdiv(processor_registers::get_float(result), processor_registers::get_float(left), processor_registers::get_float(right));
    }

    void float_operations::negate(const machine_register result, const machine_register value) const {
        p_state.compiler.fneg(processor_registers::get_float(result), processor_registers::get_float(value));
    }
} // shade
