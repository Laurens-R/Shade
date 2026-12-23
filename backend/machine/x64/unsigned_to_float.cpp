//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "unsigned_to_float.hpp"

#include <asmjit/x86.h>

#include "../machine_state.hpp"
#include "../processor_registers.hpp"

namespace shade {
    unsigned_to_float::unsigned_to_float(machine_state &state) : p_state(state) {
    }

    void unsigned_to_float::convert_signed(const machine_register result, const machine_register value) const {
        if (result.type == machine_type::f32) {
            p_state.compiler.cvtsi2ss(processor_registers::get_float(result), processor_registers::get_integer(value));
        } else {
            p_state.compiler.cvtsi2sd(processor_registers::get_float(result), processor_registers::get_integer(value));
        }
    }

    void unsigned_to_float::convert(const machine_register result, const machine_register value) const {
        auto &compiler = p_state.compiler;
        const auto source = processor_registers::get_integer(value);
        const auto target = processor_registers::get_float(result);
        const auto half = processor_registers::create(p_state, machine_type::i64);
        const auto half_register = processor_registers::get_integer(half);
        const auto lowest_bit = compiler.new_gp64();
        const auto large = compiler.new_label();
        const auto end = compiler.new_label();

        compiler.test(source, source);
        compiler.js(large);
        convert_signed(result, value);
        compiler.jmp(end);

        compiler.bind(large);
        compiler.mov(half_register, source);
        compiler.shr(half_register, 1);
        //the bit that is shifted out still decides whether the number is exactly halfway
        compiler.mov(lowest_bit, source);
        compiler.and_(lowest_bit, 1);
        compiler.or_(half_register, lowest_bit);
        convert_signed(result, half);

        if (result.type == machine_type::f32) {
            compiler.addss(target, target);
        } else {
            compiler.addsd(target, target);
        }

        compiler.bind(end);
    }
} // shade
