//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "float_selection.hpp"

#include <cstdint>
#include <utility>

#include <asmjit/x86.h>

#include "../machine_state.hpp"
#include "../processor_registers.hpp"
#include "float_instruction_set.hpp"

namespace shade {
    namespace {
        /// With NaN, only the last of these is true, as for every `float_comparison`.
        asmjit::x86::CmpImm get_predicate(const float_comparison kind) {
            switch (kind) {
                case float_comparison::equal: return asmjit::x86::CmpImm::kEQ;
                case float_comparison::less: return asmjit::x86::CmpImm::kLT;
                case float_comparison::less_equal: return asmjit::x86::CmpImm::kLE;
                case float_comparison::not_equal: return asmjit::x86::CmpImm::kNEQ;
            }

            std::unreachable();
        }
    }

    float_selection::float_selection(machine_state &state) : p_state(state) {
    }

    void float_selection::select_with_mask(const machine_register mask, const value_selection &values) const {
        const float_instruction_set instructions(p_state);
        const auto type = values.result.type;
        const auto mask_register = processor_registers::get_float(mask);
        const auto chosen = processor_registers::get_float(processor_registers::create(p_state, type));

        instructions.calculate(float_instructions::bitwise_and, type, chosen, processor_registers::get_float(values.if_true), mask_register);
        //this inverts the mask before it is used
        instructions.calculate(float_instructions::bitwise_and_not, type, mask_register, mask_register, processor_registers::get_float(values.if_false));
        instructions.calculate(float_instructions::bitwise_or, type, chosen, chosen, mask_register);
        instructions.emit(float_instructions::copy, type, processor_registers::get_float(values.result), chosen);
    }

    void float_selection::select(const machine_register condition, const value_selection &values) const {
        auto &compiler = p_state.compiler;
        const auto mask = processor_registers::create(p_state, values.result.type);
        const auto source = processor_registers::get_integer(condition).r8();

        //0 stays 0, and 1 becomes -1, which has all bits set
        if (values.result.type == machine_type::f32) {
            const auto bits = compiler.new_gp32();
            compiler.movzx(bits, source);
            compiler.neg(bits);
            float_instruction_set(p_state).emit(float_instructions::move_bits, mask.type, processor_registers::get_float(mask), bits);
        } else {
            const auto bits = compiler.new_gp64();
            compiler.movzx(bits, source);
            compiler.neg(bits);
            float_instruction_set(p_state).emit(float_instructions::move_bits, mask.type, processor_registers::get_float(mask), bits);
        }

        select_with_mask(mask, values);
    }

    void float_selection::select_if(const float_comparison kind, const machine_register left, const machine_register right, const value_selection &values) const {
        const auto mask = processor_registers::create(p_state, values.result.type);
        const asmjit::Imm predicate(static_cast<uint32_t>(get_predicate(kind)));

        float_instruction_set(p_state).calculate(float_instructions::compare_mask, mask.type, processor_registers::get_float(mask), processor_registers::get_float(left), processor_registers::get_float(right), predicate);
        select_with_mask(mask, values);
    }
} // shade
