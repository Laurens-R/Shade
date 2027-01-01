//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "simd_sum.hpp"

#include <cstdint>

#include <asmjit/x86.h>

#include "../machine_constant.hpp"
#include "../machine_state.hpp"
#include "../machine_type.hpp"
#include "../processor_registers.hpp"
#include "../simd_operations.hpp"

namespace shade {
    simd_sum::simd_sum(machine_state &state) : p_state(state) {
    }

    void simd_sum::add_integers(const simd_element element, const machine_register result, const machine_register value) const {
        auto &compiler = p_state.compiler;
        const simd_operations simd(p_state);
        const auto total = processor_registers::create(p_state, machine_type::simd128);
        const auto part = processor_registers::create(p_state, machine_type::simd128);
        const auto total_register = processor_registers::get_vector(total);
        const auto part_register = processor_registers::get_vector(part);
        //the order does not matter for integers, so half of the elements can be added at a time
        const machine_register lower_half{value.number, machine_type::simd128};

        if (value.type == machine_type::simd256) {
            compiler.vextracti128(part_register, processor_registers::get_vector(value), 1);
            simd.add(element, total, lower_half, part);
        } else {
            compiler.vmovaps(total_register, processor_registers::get_vector(lower_half));
        }

        uint32_t element_size = get_bit_count(element) / 8;
        auto added_element = element;

        if (element == simd_element::i8) {
            //the sum of 8 bytes, in each half of the register
            simd.splat(simd_element::i8, part, machine_constant{0});
            compiler.vpsadbw(total_register, total_register, part_register);
            element_size = 8;
            added_element = simd_element::i64;
        }

        for (uint32_t distance = 8; distance >= element_size; distance /= 2) {
            compiler.vpsrldq(part_register, total_register, distance);
            simd.add(added_element, total, total, part);
        }

        simd.extract(element, result, total, 0);
    }

    void simd_sum::add_numbers(const simd_element element, const machine_register result, const machine_register value) const {
        auto &compiler = p_state.compiler;
        const auto total = processor_registers::create(p_state, value.type);
        const auto total_register = processor_registers::get_vector(total);
        const auto source = processor_registers::get_vector(value);
        const auto lower_half = asmjit::x86::xmm(total.number);
        const auto target = processor_registers::get_float(result);

        //each half of a register with 256 bits gets a sum of its own
        if (element == simd_element::f32) {
            compiler.vhaddps(total_register, source, source);
            compiler.vhaddps(total_register, total_register, total_register);
        } else {
            compiler.vhaddpd(total_register, source, source);
        }

        if (value.type == machine_type::simd128) {
            compiler.vmovaps(target, lower_half);
            return;
        }

        const auto upper_half = compiler.new_xmm();
        compiler.vextractf128(upper_half, total_register, 1);

        if (element == simd_element::f32) {
            compiler.vaddss(target, lower_half, upper_half);
        } else {
            compiler.vaddsd(target, lower_half, upper_half);
        }
    }

    void simd_sum::add(const simd_element element, const machine_register result, const machine_register value) const {
        if (is_floating_point(element)) {
            add_numbers(element, result, value);
        } else {
            add_integers(element, result, value);
        }
    }
} // shade
