//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "float_to_integer.hpp"

#include <bit>
#include <cstdint>
#include <limits>

#include <asmjit/x86.h>

#include "../machine_state.hpp"
#include "../processor_registers.hpp"
#include "../value_operations.hpp"
#include "float_instruction_set.hpp"

namespace shade {
    float_to_integer::float_to_integer(machine_state &state) : p_state(state) {
    }

    machine_register float_to_integer::create_constant(const double value) const {
        const value_operations values(p_state);
        const auto result = values.create_register(machine_type::f64);

        values.constant(result, std::bit_cast<uint64_t>(value));

        return result;
    }

    machine_register float_to_integer::create_number(const machine_register value) const {
        const float_instruction_set instructions(p_state);
        auto source = processor_registers::get_float(value);

        if (value.type == machine_type::f32) {
            //exact, so the number is still rounded only once
            const auto extended = p_state.compiler.new_xmm_sd();
            instructions.convert(float_instructions::from_other_float, machine_type::f64, extended, source);
            source = extended;
        }

        const auto result = processor_registers::create(p_state, machine_type::f64);
        const auto number = processor_registers::get_float(result);

        //the comparison gives only zeros for NaN, and only ones for every other number
        instructions.calculate(float_instructions::compare_mask, machine_type::f64, number, source, source, asmjit::Imm(static_cast<uint32_t>(asmjit::x86::CmpImm::kORD)));
        instructions.calculate(float_instructions::bitwise_and, machine_type::f64, number, number, source);

        return result;
    }

    void float_to_integer::convert_within_limits(const machine_register result, const machine_register value, const int64_t minimum, const int64_t maximum) const {
        auto &compiler = p_state.compiler;
        const float_instruction_set instructions(p_state);
        const auto number = processor_registers::get_float(create_number(value));
        const auto integer = compiler.new_gp64();

        instructions.calculate(float_instructions::largest, machine_type::f64, number, number, processor_registers::get_float(create_constant(static_cast<double>(minimum))));
        instructions.calculate(float_instructions::smallest, machine_type::f64, number, number, processor_registers::get_float(create_constant(static_cast<double>(maximum))));
        //an unsigned i32 does not fit in a signed one
        instructions.emit(float_instructions::to_integer, machine_type::f64, integer, number);
        compiler.mov(processor_registers::get_integer(result), integer.r32());
    }

    void float_to_integer::convert_to_signed_i64(const machine_register result, const machine_register value) const {
        auto &compiler = p_state.compiler;
        const float_instruction_set instructions(p_state);
        const auto number = processor_registers::get_float(create_number(value));
        const auto first_too_large = processor_registers::get_float(create_constant(0x1p63));
        const auto integer = compiler.new_gp64();
        const auto maximum = compiler.new_gp64();

        //a number that is too small already gives the smallest integer
        instructions.emit(float_instructions::to_integer, machine_type::f64, integer, number);
        compiler.mov(maximum, std::numeric_limits<int64_t>::max());
        instructions.emit(float_instructions::compare_flags, machine_type::f64, number, first_too_large);
        compiler.cmovae(integer, maximum);
        compiler.mov(processor_registers::get_integer(result), integer);
    }

    void float_to_integer::convert_to_unsigned_i64(const machine_register result, const machine_register value) const {
        auto &compiler = p_state.compiler;
        const float_instruction_set instructions(p_state);
        const auto number = processor_registers::get_float(create_number(value));
        const auto half_of_range = processor_registers::get_float(create_constant(0x1p63));
        const auto first_too_large = processor_registers::get_float(create_constant(0x1p64));
        const auto reduced_number = compiler.new_xmm_sd();
        const auto integer = compiler.new_gp64();
        const auto large_integer = compiler.new_gp64();
        const auto highest_bit = compiler.new_gp64();
        const auto maximum = compiler.new_gp64();

        instructions.calculate(float_instructions::largest, machine_type::f64, number, number, processor_registers::get_float(create_constant(0)));
        instructions.emit(float_instructions::to_integer, machine_type::f64, integer, number);

        //from 2^63 on, every f64 is an integer and the subtraction is exact, so nothing is rounded
        instructions.calculate(float_instructions::subtract, machine_type::f64, reduced_number, number, half_of_range);
        instructions.emit(float_instructions::to_integer, machine_type::f64, large_integer, reduced_number);
        compiler.mov(highest_bit, uint64_t{1} << 63);
        compiler.xor_(large_integer, highest_bit);
        compiler.mov(maximum, std::numeric_limits<uint64_t>::max());

        instructions.emit(float_instructions::compare_flags, machine_type::f64, number, half_of_range);
        compiler.cmovae(integer, large_integer);
        instructions.emit(float_instructions::compare_flags, machine_type::f64, number, first_too_large);
        compiler.cmovae(integer, maximum);
        compiler.mov(processor_registers::get_integer(result), integer);
    }

    void float_to_integer::convert_to_signed(const machine_register result, const machine_register value) const {
        if (result.type == machine_type::i64) {
            convert_to_signed_i64(result, value);
        } else {
            const int64_t maximum = (int64_t{1} << (get_bit_count(result.type) - 1)) - 1;
            convert_within_limits(result, value, -maximum - 1, maximum);
        }
    }

    void float_to_integer::convert_to_unsigned(const machine_register result, const machine_register value) const {
        if (result.type == machine_type::i64) {
            convert_to_unsigned_i64(result, value);
        } else {
            convert_within_limits(result, value, 0, (int64_t{1} << get_bit_count(result.type)) - 1);
        }
    }
} // shade
