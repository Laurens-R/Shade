//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "simd_to_float.hpp"

#include <bit>
#include <cstdint>

#include <asmjit/x86.h>

#include "../machine_constant.hpp"
#include "../machine_state.hpp"
#include "../processor_registers.hpp"
#include "../simd_element.hpp"
#include "../simd_operations.hpp"

namespace shade {
    simd_to_float::simd_to_float(machine_state &state) : p_state(state) {
    }

    void simd_to_float::convert_unsigned(const machine_register result, const machine_register value) const {
        auto &compiler = p_state.compiler;
        const simd_operations simd(p_state);
        const auto lower_half = processor_registers::create(p_state, result.type);
        const auto upper_half = processor_registers::create(p_state, result.type);
        const auto constant = processor_registers::create(p_state, result.type);
        const auto lower = processor_registers::get_vector(lower_half);
        const auto upper = processor_registers::get_vector(upper_half);

        //16 bits always fit in an f32, and so does their multiple of 2^16. Only the addition rounds.
        simd.splat(simd_element::i32, constant, machine_constant{0xFFFF});
        simd.bitwise_and(lower_half, value, constant);
        simd.shift_right_unsigned(simd_element::i32, upper_half, value, machine_constant{16});
        compiler.vcvtdq2ps(lower, lower);
        compiler.vcvtdq2ps(upper, upper);
        simd.splat(simd_element::f32, constant, machine_constant{std::bit_cast<uint32_t>(0x1p16F)});
        simd.multiply(simd_element::f32, upper_half, upper_half, constant);
        simd.add(simd_element::f32, result, upper_half, lower_half);
    }
} // shade
