//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "simd_to_integer.hpp"

#include <bit>
#include <cstdint>

#include <asmjit/x86.h>

#include "../comparison_kind.hpp"
#include "../machine_constant.hpp"
#include "../machine_state.hpp"
#include "../processor_registers.hpp"
#include "../simd_element.hpp"
#include "../simd_operations.hpp"

namespace shade {
    namespace {
        constexpr machine_constant first_too_large_for_signed{std::bit_cast<uint32_t>(0x1p31F)};
        constexpr machine_constant first_too_large_for_unsigned{std::bit_cast<uint32_t>(0x1p32F)};
    }

    simd_to_integer::simd_to_integer(machine_state &state) : p_state(state) {
    }

    void simd_to_integer::convert_to_signed(const machine_register result, const machine_register value) const {
        const simd_operations simd(p_state);
        const auto integer = processor_registers::create(p_state, result.type);
        const auto limit = processor_registers::create(p_state, result.type);
        const auto mask = processor_registers::create(p_state, result.type);

        p_state.compiler.vcvtps2dq(processor_registers::get_vector(integer), processor_registers::get_vector(value));
        simd.splat(simd_element::f32, limit, first_too_large_for_signed);
        simd.compare(float_comparison::less_equal, simd_element::f32, mask, limit, value);
        //the smallest integer, which a number that is too large gives, becomes the largest one
        simd.bitwise_xor(integer, integer, mask);
        simd.compare(float_comparison::equal, simd_element::f32, mask, value, value);
        simd.bitwise_and(result, integer, mask);
    }

    void simd_to_integer::convert_to_unsigned(const machine_register result, const machine_register value) const {
        auto &compiler = p_state.compiler;
        const simd_operations simd(p_state);
        const auto number = processor_registers::create(p_state, result.type);
        const auto limit = processor_registers::create(p_state, result.type);
        const auto is_large = processor_registers::create(p_state, result.type);
        const auto distance = processor_registers::create(p_state, result.type);
        const auto integer = processor_registers::create(p_state, result.type);

        //0 for NaN too
        simd.splat(simd_element::f32, limit, machine_constant{0});
        simd.float_max(simd_element::f32, number, value, limit);

        //from 2^31 on, every f32 is an integer and the subtraction is exact, so nothing is rounded
        simd.splat(simd_element::f32, limit, first_too_large_for_signed);
        simd.compare(float_comparison::less_equal, simd_element::f32, is_large, limit, number);
        simd.bitwise_and(distance, is_large, limit);
        simd.subtract(simd_element::f32, distance, number, distance);
        compiler.vcvtps2dq(processor_registers::get_vector(integer), processor_registers::get_vector(distance));
        simd.shift_left(simd_element::i32, is_large, is_large, machine_constant{31});
        simd.bitwise_xor(integer, integer, is_large);

        simd.splat(simd_element::f32, limit, first_too_large_for_unsigned);
        simd.compare(float_comparison::less_equal, simd_element::f32, limit, limit, number);
        simd.bitwise_or(result, integer, limit);
    }
} // shade
