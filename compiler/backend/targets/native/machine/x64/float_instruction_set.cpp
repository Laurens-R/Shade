//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "float_instruction_set.hpp"

namespace shade {
    float_instruction_set::float_instruction_set(machine_state &state) : p_state(state) {
    }

    asmjit::InstId float_instruction_set::get_instruction(const float_instruction &instruction, const machine_type type) const {
        if (type == machine_type::f32) {
            return p_state.uses_simd ? instruction.newer_f32 : instruction.older_f32;
        }

        return p_state.uses_simd ? instruction.newer_f64 : instruction.older_f64;
    }

    void float_instruction_set::emit(const float_instruction &instruction, const machine_type type, const asmjit::Operand &target, const asmjit::Operand &source) const {
        p_state.compiler.emit(get_instruction(instruction, type), target, source);
    }

    void float_instruction_set::calculate(const float_instruction &instruction, const machine_type type, const asmjit::x86::Vec &result, const asmjit::x86::Vec &left, const asmjit::x86::Vec &right, const asmjit::Operand &kind) const {
        const auto id = get_instruction(instruction, type);

        if (p_state.uses_simd) {
            p_state.compiler.emit(id, result, left, right, kind);
        } else if (result.id() == left.id()) {
            p_state.compiler.emit(id, result, right, kind);
        } else {
            //the older form overwrites its left operand, and the result can be the same register as the right one
            const auto number = type == machine_type::f32 ? p_state.compiler.new_xmm_ss() : p_state.compiler.new_xmm_sd();
            emit(float_instructions::copy, type, number, left);
            p_state.compiler.emit(id, number, right, kind);
            emit(float_instructions::copy, type, result, number);
        }
    }

    void float_instruction_set::convert(const float_instruction &instruction, const machine_type type, const asmjit::x86::Vec &result, const asmjit::Operand &value) const {
        const auto id = get_instruction(instruction, type);

        if (!p_state.uses_simd) {
            p_state.compiler.emit(id, result, value);
            return;
        }

        //the newer form takes the rest of its result from another register, which must not be one that the processor still has to wait for
        const auto rest = p_state.compiler.new_xmm();
        p_state.compiler.vxorps(rest, rest, rest);
        p_state.compiler.emit(id, result, rest, value);
    }
} // shade
