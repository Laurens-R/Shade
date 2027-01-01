//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "simd_shuffle.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <asmjit/x86.h>

#include "../machine_state.hpp"
#include "../machine_type.hpp"
#include "../processor_registers.hpp"
#include "../simd_operations.hpp"
#include "../value_operations.hpp"
#include "element_instructions.hpp"

namespace shade {
    namespace {
        namespace Inst = asmjit::x86::Inst;

        constexpr element_instructions interleave_lower{.i8 = Inst::kIdVpunpcklbw, .i16 = Inst::kIdVpunpcklwd, .i32 = Inst::kIdVpunpckldq, .i64 = Inst::kIdVpunpcklqdq, .f32 = Inst::kIdVunpcklps, .f64 = Inst::kIdVunpcklpd};
        constexpr element_instructions interleave_upper{.i8 = Inst::kIdVpunpckhbw, .i16 = Inst::kIdVpunpckhwd, .i32 = Inst::kIdVpunpckhdq, .i64 = Inst::kIdVpunpckhqdq, .f32 = Inst::kIdVunpckhps, .f64 = Inst::kIdVunpckhpd};
    }

    simd_shuffle::simd_shuffle(machine_state &state) : p_state(state) {
    }

    void simd_shuffle::interleave(const simd_element element, const machine_register result, const shuffle_pattern &pattern) const {
        const auto &instructions = pattern.kind == shuffle_kind::interleave_lower ? interleave_lower : interleave_upper;
        p_state.compiler.emit(instructions.get(element), processor_registers::get_vector(result), processor_registers::get_vector(pattern.first), processor_registers::get_vector(pattern.second));
    }

    void simd_shuffle::move_elements(const machine_register result, const shuffle_pattern &pattern) const {
        auto &compiler = p_state.compiler;
        const auto positions = pattern.get_positions(4);
        const auto target = processor_registers::get_vector(result);
        const auto source = processor_registers::get_vector(pattern.first);

        if (result.type == machine_type::simd128) {
            uint32_t order = 0;

            for (size_t index = 0; index < positions.size(); index++) {
                order |= static_cast<uint32_t>(positions[index]) << (index * 2);
            }

            compiler.vpshufd(target, source, order);
            return;
        }

        std::vector<uint8_t> bytes;

        for (const auto position : positions) {
            bytes.insert(bytes.end(), {position, 0, 0, 0});
        }

        const auto indexes = processor_registers::create(p_state, result.type);
        simd_operations(p_state).constant(indexes, bytes);
        compiler.vpermd(target, processor_registers::get_vector(indexes), source);
    }

    void simd_shuffle::move_bytes(const machine_register result, const shuffle_pattern &pattern) const {
        constexpr size_t half_size = 16;
        constexpr uint8_t no_byte = 0x80;

        auto &compiler = p_state.compiler;
        const simd_operations simd(p_state);
        const auto positions = pattern.get_positions(1);
        const size_t size = positions.size();
        std::optional<machine_register> joined;

        const auto add_bytes = [&](const machine_register value, const size_t first_position, const bool has_swapped_halves) {
            std::vector<uint8_t> indexes(size, no_byte);

            for (size_t index = 0; index < size; index++) {
                const size_t position = positions[index] - first_position;

                //the instruction only reaches the bytes in the same half. A position in the other value is too large.
                if (positions[index] >= first_position && position < size && (position / half_size != index / half_size) == has_swapped_halves) {
                    indexes[index] = static_cast<uint8_t>(position % half_size);
                }
            }

            if (std::ranges::all_of(indexes, [](const uint8_t index) { return index == no_byte; })) {
                return;
            }

            const auto part = processor_registers::create(p_state, result.type);
            const auto index_register = processor_registers::create(p_state, result.type);
            const auto part_vector = processor_registers::get_vector(part);
            auto source = processor_registers::get_vector(value);

            if (has_swapped_halves) {
                constexpr uint32_t swapped_order = 0b01'00'11'10;
                compiler.vpermq(part_vector, source, swapped_order);
                source = part_vector;
            }

            simd.constant(index_register, indexes);
            compiler.vpshufb(part_vector, source, processor_registers::get_vector(index_register));

            if (joined) {
                simd.bitwise_or(*joined, *joined, part);
            } else {
                joined = part;
            }
        };

        add_bytes(pattern.first, 0, false);
        add_bytes(pattern.first, 0, true);

        if (pattern.kind != shuffle_kind::one_value && pattern.kind != shuffle_kind::one_element) {
            add_bytes(pattern.second, size, false);
            add_bytes(pattern.second, size, true);
        }

        value_operations(p_state).copy(result, *joined);
    }

    void simd_shuffle::shuffle(const simd_element element, const machine_register result, const shuffle_pattern &pattern) const {
        const bool is_interleaved = pattern.kind == shuffle_kind::interleave_lower || pattern.kind == shuffle_kind::interleave_upper;
        const bool is_one_value = pattern.kind == shuffle_kind::one_element || pattern.kind == shuffle_kind::one_value;

        if (pattern.kind == shuffle_kind::copy) {
            value_operations(p_state).copy(result, pattern.first);
        } else if (pattern.kind == shuffle_kind::one_element && pattern.positions[0] == 0) {
            p_state.compiler.emit(splat_instructions.get(element), processor_registers::get_vector(result), asmjit::x86::xmm(pattern.first.number));
        } else if (is_interleaved && result.type == machine_type::simd128) {
            interleave(element, result, pattern);
        } else if (is_one_value && get_bit_count(element) >= 32) {
            move_elements(result, pattern);
        } else {
            move_bytes(result, pattern);
        }
    }
} // shade
