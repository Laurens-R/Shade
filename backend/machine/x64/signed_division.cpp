//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "signed_division.hpp"

#include "../machine_state.hpp"
#include "../processor_registers.hpp"

namespace shade {
    signed_division::signed_division(machine_state &state) : p_state(state) {
    }

    signed_division::division_result signed_division::divide(const machine_type type, const asmjit::x86::Gp &dividend, const asmjit::x86::Gp &divisor) const {
        auto &compiler = p_state.compiler;
        //idiv replaces the low half of the dividend by the quotient, and the high half by the remainder
        const auto quotient = processor_registers::get_integer(processor_registers::create(p_state, type));
        const auto remainder = processor_registers::get_integer(processor_registers::create(p_state, type));
        const auto end = compiler.new_label();

        compiler.mov(quotient, dividend);

        //the quotient of an i8 or i16 always fits in the 32 bits of the division, so only the larger types can stop the program
        if (type == machine_type::i32 || type == machine_type::i64) {
            const auto divide = compiler.new_label();

            compiler.cmp(divisor, -1);
            compiler.jne(divide);
            compiler.neg(quotient);
            compiler.xor_(remainder, remainder);
            compiler.jmp(end);
            compiler.bind(divide);
        }

        if (type == machine_type::i64) {
            compiler.cqo(remainder, quotient);
        } else {
            compiler.cdq(remainder, quotient);
        }

        compiler.idiv(remainder, quotient, divisor);
        compiler.bind(end);

        return {quotient, remainder};
    }
} // shade
