//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../integer_operations.hpp"

#include <asmjit/x86.h>

#include "../machine_state.hpp"
#include "../machine_type.hpp"
#include "../processor_registers.hpp"
#include "constant_operand.hpp"
#include "signed_division.hpp"

namespace shade {
    namespace {
        asmjit::x86::Gp create_integer(machine_state &state, const machine_type type) {
            return processor_registers::get_integer(processor_registers::create(state, type));
        }

        /// A new register with the same value. Most instructions replace their first operand, which must keep its value here.
        asmjit::x86::Gp create_copy(machine_state &state, const machine_register value) {
            const auto copy = create_integer(state, value.type);
            state.compiler.mov(copy, processor_registers::get_integer(value));

            return copy;
        }

        /// A new register with the value, in which the undefined bits of a small type are filled with its sign.
        asmjit::x86::Gp extend_signed(machine_state &state, const machine_register value) {
            if (value.type != machine_type::i8 && value.type != machine_type::i16) {
                return create_copy(state, value);
            }

            const auto source = processor_registers::get_integer(value);
            const auto extended = create_integer(state, value.type);
            state.compiler.movsx(extended, value.type == machine_type::i8 ? source.r8() : source.r16());

            return extended;
        }

        /// A new register with the value, in which the undefined bits of a small type are filled with zeros.
        asmjit::x86::Gp extend_unsigned(machine_state &state, const machine_register value) {
            if (value.type != machine_type::i8 && value.type != machine_type::i16) {
                return create_copy(state, value);
            }

            const auto source = processor_registers::get_integer(value);
            const auto extended = create_integer(state, value.type);
            state.compiler.movzx(extended, value.type == machine_type::i8 ? source.r8() : source.r16());

            return extended;
        }

        /// The number of positions of a shift, without the bits that do not count.
        asmjit::x86::Gp get_shift_count(machine_state &state, const machine_register value) {
            //the processor itself ignores the other bits for 32 and 64 bits
            if (value.type != machine_type::i8 && value.type != machine_type::i16) {
                return processor_registers::get_integer(value).r8();
            }

            const auto count = create_copy(state, value);
            state.compiler.and_(count, get_bit_count(value.type) - 1);

            return count.r8();
        }

        signed_division::division_result divide_signed_numbers(machine_state &state, const machine_register left, const machine_register right) {
            const auto dividend = extend_signed(state, left);
            const auto divisor = extend_signed(state, right);

            return signed_division(state).divide(left.type, dividend, divisor);
        }

        signed_division::division_result divide_unsigned_numbers(machine_state &state, const machine_register left, const machine_register right) {
            //div replaces the low half of the dividend by the quotient, and the high half by the remainder
            const auto quotient = extend_unsigned(state, left);
            const auto remainder = create_integer(state, left.type);
            const auto divisor = extend_unsigned(state, right);

            state.compiler.xor_(remainder, remainder);
            state.compiler.div(remainder, quotient, divisor);

            return {quotient, remainder};
        }
    }

    integer_operations::integer_operations(machine_state &state) : p_state(state) {
    }

    void integer_operations::add(const machine_register result, const machine_register left, const machine_register right) const {
        const auto sum = create_copy(p_state, left);

        p_state.compiler.add(sum, processor_registers::get_integer(right));
        p_state.compiler.mov(processor_registers::get_integer(result), sum);
    }

    void integer_operations::add(const machine_register result, const machine_register left, const machine_constant right) const {
        const auto sum = create_copy(p_state, left);

        p_state.compiler.emit(asmjit::x86::Inst::kIdAdd, sum, constant_operand::create(p_state, left.type, right));
        p_state.compiler.mov(processor_registers::get_integer(result), sum);
    }

    void integer_operations::subtract(const machine_register result, const machine_register left, const machine_register right) const {
        const auto difference = create_copy(p_state, left);

        p_state.compiler.sub(difference, processor_registers::get_integer(right));
        p_state.compiler.mov(processor_registers::get_integer(result), difference);
    }

    void integer_operations::subtract(const machine_register result, const machine_register left, const machine_constant right) const {
        const auto difference = create_copy(p_state, left);

        p_state.compiler.emit(asmjit::x86::Inst::kIdSub, difference, constant_operand::create(p_state, left.type, right));
        p_state.compiler.mov(processor_registers::get_integer(result), difference);
    }

    void integer_operations::multiply(const machine_register result, const machine_register left, const machine_register right) const {
        const auto product = create_copy(p_state, left);

        p_state.compiler.imul(product, processor_registers::get_integer(right));
        p_state.compiler.mov(processor_registers::get_integer(result), product);
    }

    void integer_operations::negate(const machine_register result, const machine_register value) const {
        const auto negated = create_copy(p_state, value);

        p_state.compiler.neg(negated);
        p_state.compiler.mov(processor_registers::get_integer(result), negated);
    }

    void integer_operations::divide_signed(const machine_register result, const machine_register left, const machine_register right) const {
        p_state.compiler.mov(processor_registers::get_integer(result), divide_signed_numbers(p_state, left, right).quotient);
    }

    void integer_operations::divide_unsigned(const machine_register result, const machine_register left, const machine_register right) const {
        p_state.compiler.mov(processor_registers::get_integer(result), divide_unsigned_numbers(p_state, left, right).quotient);
    }

    void integer_operations::remainder_signed(const machine_register result, const machine_register left, const machine_register right) const {
        p_state.compiler.mov(processor_registers::get_integer(result), divide_signed_numbers(p_state, left, right).remainder);
    }

    void integer_operations::remainder_unsigned(const machine_register result, const machine_register left, const machine_register right) const {
        p_state.compiler.mov(processor_registers::get_integer(result), divide_unsigned_numbers(p_state, left, right).remainder);
    }

    void integer_operations::bitwise_and(const machine_register result, const machine_register left, const machine_register right) const {
        const auto bits = create_copy(p_state, left);

        p_state.compiler.and_(bits, processor_registers::get_integer(right));
        p_state.compiler.mov(processor_registers::get_integer(result), bits);
    }

    void integer_operations::bitwise_or(const machine_register result, const machine_register left, const machine_register right) const {
        const auto bits = create_copy(p_state, left);

        p_state.compiler.or_(bits, processor_registers::get_integer(right));
        p_state.compiler.mov(processor_registers::get_integer(result), bits);
    }

    void integer_operations::bitwise_xor(const machine_register result, const machine_register left, const machine_register right) const {
        const auto bits = create_copy(p_state, left);

        p_state.compiler.xor_(bits, processor_registers::get_integer(right));
        p_state.compiler.mov(processor_registers::get_integer(result), bits);
    }

    void integer_operations::bitwise_not(const machine_register result, const machine_register value) const {
        const auto bits = create_copy(p_state, value);

        p_state.compiler.not_(bits);
        p_state.compiler.mov(processor_registers::get_integer(result), bits);
    }

    void integer_operations::shift_left(const machine_register result, const machine_register left, const machine_register right) const {
        const auto shifted = create_copy(p_state, left);

        p_state.compiler.shl(shifted, get_shift_count(p_state, right));
        p_state.compiler.mov(processor_registers::get_integer(result), shifted);
    }

    void integer_operations::shift_right_signed(const machine_register result, const machine_register left, const machine_register right) const {
        const auto shifted = extend_signed(p_state, left);

        p_state.compiler.sar(shifted, get_shift_count(p_state, right));
        p_state.compiler.mov(processor_registers::get_integer(result), shifted);
    }

    void integer_operations::shift_right_unsigned(const machine_register result, const machine_register left, const machine_register right) const {
        const auto shifted = extend_unsigned(p_state, left);

        p_state.compiler.shr(shifted, get_shift_count(p_state, right));
        p_state.compiler.mov(processor_registers::get_integer(result), shifted);
    }
} // shade
