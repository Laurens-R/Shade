//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../integer_operations.hpp"

#include <asmjit/a64.h>

#include "../machine_state.hpp"
#include "../machine_type.hpp"
#include "../processor_registers.hpp"
#include "constant_operand.hpp"

namespace shade {
    namespace {
        asmjit::a64::Gp create_integer(machine_state &state, const machine_type type) {
            return processor_registers::get_integer(processor_registers::create(state, type));
        }

        /// The value with the undefined bits of a small type filled with its sign. This is the register itself if there are none.
        asmjit::a64::Gp extend_signed(machine_state &state, const machine_register value) {
            const auto source = processor_registers::get_integer(value);

            if (value.type != machine_type::i8 && value.type != machine_type::i16) {
                return source;
            }

            const auto extended = create_integer(state, value.type);

            if (value.type == machine_type::i8) {
                state.compiler.sxtb(extended, source);
            } else {
                state.compiler.sxth(extended, source);
            }

            return extended;
        }

        /// The value with the undefined bits of a small type filled with zeros. This is the register itself if there are none.
        asmjit::a64::Gp extend_unsigned(machine_state &state, const machine_register value) {
            const auto source = processor_registers::get_integer(value);

            if (value.type != machine_type::i8 && value.type != machine_type::i16) {
                return source;
            }

            const auto extended = create_integer(state, value.type);

            if (value.type == machine_type::i8) {
                state.compiler.uxtb(extended, source);
            } else {
                state.compiler.uxth(extended, source);
            }

            return extended;
        }

        /// The number of positions of a shift, without the bits that do not count.
        asmjit::a64::Gp get_shift_count(machine_state &state, const machine_register value) {
            const auto source = processor_registers::get_integer(value);

            //the processor itself ignores the other bits for 32 and 64 bits
            if (value.type != machine_type::i8 && value.type != machine_type::i16) {
                return source;
            }

            const auto count = create_integer(state, value.type);
            state.compiler.and_(count, source, get_bit_count(value.type) - 1);

            return count;
        }
    }

    integer_operations::integer_operations(machine_state &state) : p_state(state) {
    }

    void integer_operations::add(const machine_register result, const machine_register left, const machine_register right) const {
        p_state.compiler.add(processor_registers::get_integer(result), processor_registers::get_integer(left), processor_registers::get_integer(right));
    }

    void integer_operations::add(const machine_register result, const machine_register left, const machine_constant right) const {
        p_state.compiler.emit(asmjit::a64::Inst::kIdAdd, processor_registers::get_integer(result), processor_registers::get_integer(left), constant_operand::create(p_state, left.type, right, false));
    }

    void integer_operations::subtract(const machine_register result, const machine_register left, const machine_register right) const {
        p_state.compiler.sub(processor_registers::get_integer(result), processor_registers::get_integer(left), processor_registers::get_integer(right));
    }

    void integer_operations::subtract(const machine_register result, const machine_register left, const machine_constant right) const {
        p_state.compiler.emit(asmjit::a64::Inst::kIdSub, processor_registers::get_integer(result), processor_registers::get_integer(left), constant_operand::create(p_state, left.type, right, false));
    }

    void integer_operations::multiply(const machine_register result, const machine_register left, const machine_register right) const {
        p_state.compiler.mul(processor_registers::get_integer(result), processor_registers::get_integer(left), processor_registers::get_integer(right));
    }

    void integer_operations::negate(const machine_register result, const machine_register value) const {
        p_state.compiler.neg(processor_registers::get_integer(result), processor_registers::get_integer(value));
    }

    void integer_operations::divide_signed(const machine_register result, const machine_register left, const machine_register right) const {
        const auto dividend = extend_signed(p_state, left);
        const auto divisor = extend_signed(p_state, right);

        p_state.compiler.sdiv(processor_registers::get_integer(result), dividend, divisor);
    }

    void integer_operations::divide_unsigned(const machine_register result, const machine_register left, const machine_register right) const {
        const auto dividend = extend_unsigned(p_state, left);
        const auto divisor = extend_unsigned(p_state, right);

        p_state.compiler.udiv(processor_registers::get_integer(result), dividend, divisor);
    }

    void integer_operations::remainder_signed(const machine_register result, const machine_register left, const machine_register right) const {
        const auto dividend = extend_signed(p_state, left);
        const auto divisor = extend_signed(p_state, right);
        const auto quotient = create_integer(p_state, result.type);

        p_state.compiler.sdiv(quotient, dividend, divisor);
        p_state.compiler.msub(processor_registers::get_integer(result), quotient, divisor, dividend);
    }

    void integer_operations::remainder_unsigned(const machine_register result, const machine_register left, const machine_register right) const {
        const auto dividend = extend_unsigned(p_state, left);
        const auto divisor = extend_unsigned(p_state, right);
        const auto quotient = create_integer(p_state, result.type);

        p_state.compiler.udiv(quotient, dividend, divisor);
        p_state.compiler.msub(processor_registers::get_integer(result), quotient, divisor, dividend);
    }

    void integer_operations::bitwise_and(const machine_register result, const machine_register left, const machine_register right) const {
        p_state.compiler.and_(processor_registers::get_integer(result), processor_registers::get_integer(left), processor_registers::get_integer(right));
    }

    void integer_operations::bitwise_or(const machine_register result, const machine_register left, const machine_register right) const {
        p_state.compiler.orr(processor_registers::get_integer(result), processor_registers::get_integer(left), processor_registers::get_integer(right));
    }

    void integer_operations::bitwise_xor(const machine_register result, const machine_register left, const machine_register right) const {
        p_state.compiler.eor(processor_registers::get_integer(result), processor_registers::get_integer(left), processor_registers::get_integer(right));
    }

    void integer_operations::bitwise_not(const machine_register result, const machine_register value) const {
        p_state.compiler.mvn(processor_registers::get_integer(result), processor_registers::get_integer(value));
    }

    void integer_operations::shift_left(const machine_register result, const machine_register left, const machine_register right) const {
        const auto count = get_shift_count(p_state, right);

        p_state.compiler.lsl(processor_registers::get_integer(result), processor_registers::get_integer(left), count);
    }

    void integer_operations::shift_right_signed(const machine_register result, const machine_register left, const machine_register right) const {
        const auto value = extend_signed(p_state, left);
        const auto count = get_shift_count(p_state, right);

        p_state.compiler.asr(processor_registers::get_integer(result), value, count);
    }

    void integer_operations::shift_right_unsigned(const machine_register result, const machine_register left, const machine_register right) const {
        const auto value = extend_unsigned(p_state, left);
        const auto count = get_shift_count(p_state, right);

        p_state.compiler.lsr(processor_registers::get_integer(result), value, count);
    }
} // shade
