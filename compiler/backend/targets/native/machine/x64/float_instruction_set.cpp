//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "float_instruction_set.hpp"

namespace shade {
    float_instruction_set::float_instruction_set(machine_state &state) : p_state(state) {
    }

    asmjit::InstId float_instruction_set::get_instruction(const float_instruction &instruction, const machine_type type) {
        return type == machine_type::f32 ? instruction.f32 : instruction.f64;
    }

    void float_instruction_set::emit(const float_instruction &instruction, const machine_type type, const asmjit::Operand &target, const asmjit::Operand &source) const {
        p_state.compiler.emit(get_instruction(instruction, type), target, source);
    }

    void float_instruction_set::calculate(const float_instruction &instruction, const machine_type type, const asmjit::x86::Vec &result, const asmjit::x86::Vec &left, const asmjit::x86::Vec &right, const asmjit::Operand &kind) const {
        p_state.compiler.emit(get_instruction(instruction, type), result, left, right, kind);
    }

    void float_instruction_set::convert(const float_instruction &instruction, const machine_type type, const asmjit::x86::Vec &result, const asmjit::Operand &value) const {
        //the instruction takes the rest of its result from another register, which must not be one that the processor still has to wait for
        const auto rest = p_state.compiler.new_xmm();
        p_state.compiler.vxorps(rest, rest, rest);
        p_state.compiler.emit(get_instruction(instruction, type), result, rest, value);
    }
} // shade
