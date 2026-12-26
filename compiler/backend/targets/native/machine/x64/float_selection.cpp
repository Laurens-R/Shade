//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "float_selection.hpp"

#include <utility>

#include <asmjit/x86.h>

#include "../machine_state.hpp"
#include "../processor_registers.hpp"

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
        auto &compiler = p_state.compiler;
        const auto mask_register = processor_registers::get_float(mask);
        const auto chosen = processor_registers::get_float(processor_registers::create(p_state, values.result.type));

        compiler.movaps(chosen, processor_registers::get_float(values.if_true));
        compiler.andps(chosen, mask_register);
        //this inverts the mask before it is used
        compiler.andnps(mask_register, processor_registers::get_float(values.if_false));
        compiler.orps(chosen, mask_register);
        compiler.movaps(processor_registers::get_float(values.result), chosen);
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
            compiler.movd(processor_registers::get_float(mask), bits);
        } else {
            const auto bits = compiler.new_gp64();
            compiler.movzx(bits, source);
            compiler.neg(bits);
            compiler.movq(processor_registers::get_float(mask), bits);
        }

        select_with_mask(mask, values);
    }

    void float_selection::select_if(const float_comparison kind, const machine_register left, const machine_register right, const value_selection &values) const {
        auto &compiler = p_state.compiler;
        const auto mask = processor_registers::create(p_state, values.result.type);
        const auto mask_register = processor_registers::get_float(mask);

        compiler.movaps(mask_register, processor_registers::get_float(left));

        if (values.result.type == machine_type::f32) {
            compiler.cmpss(mask_register, processor_registers::get_float(right), get_predicate(kind));
        } else {
            compiler.cmpsd(mask_register, processor_registers::get_float(right), get_predicate(kind));
        }

        select_with_mask(mask, values);
    }
} // shade
