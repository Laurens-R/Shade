//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../float_operations.hpp"

#include <cstdint>

#include <asmjit/x86.h>

#include "../machine_state.hpp"
#include "../processor_registers.hpp"
#include "../value_operations.hpp"

namespace shade {
    namespace {
        /// Does the instruction for the type of the result.
        void calculate(machine_state &state, const asmjit::InstId instruction_for_f32, const asmjit::InstId instruction_for_f64, const machine_register result, const machine_register left, const machine_register right) {
            //the instruction overwrites its left operand, and the result can be the same register as the right one
            const auto number = processor_registers::get_float(processor_registers::create(state, result.type));

            state.compiler.movaps(number, processor_registers::get_float(left));
            state.compiler.emit(result.type == machine_type::f32 ? instruction_for_f32 : instruction_for_f64, number, processor_registers::get_float(right));
            state.compiler.movaps(processor_registers::get_float(result), number);
        }
    }

    void float_operations::add(const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, asmjit::x86::Inst::kIdAddss, asmjit::x86::Inst::kIdAddsd, result, left, right);
    }

    void float_operations::subtract(const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, asmjit::x86::Inst::kIdSubss, asmjit::x86::Inst::kIdSubsd, result, left, right);
    }

    void float_operations::multiply(const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, asmjit::x86::Inst::kIdMulss, asmjit::x86::Inst::kIdMulsd, result, left, right);
    }

    void float_operations::divide(const machine_register result, const machine_register left, const machine_register right) const {
        calculate(p_state, asmjit::x86::Inst::kIdDivss, asmjit::x86::Inst::kIdDivsd, result, left, right);
    }

    void float_operations::negate(const machine_register result, const machine_register value) const {
        const value_operations values(p_state);
        const auto number = values.create_register(result.type);

        values.constant(number, uint64_t{1} << (get_bit_count(result.type) - 1));
        p_state.compiler.xorps(processor_registers::get_float(number), processor_registers::get_float(value));
        values.copy(result, number);
    }
} // shade
