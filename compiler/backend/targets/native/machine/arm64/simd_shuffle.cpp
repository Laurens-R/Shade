//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "simd_shuffle.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

#include <asmjit/a64.h>

#include "../machine_state.hpp"
#include "../machine_type.hpp"
#include "../processor_registers.hpp"
#include "../simd_operations.hpp"
#include "../value_operations.hpp"
#include "register_pair.hpp"
#include "vector_elements.hpp"

namespace shade {
    simd_shuffle::simd_shuffle(machine_state &state) : p_state(state) {
    }

    void simd_shuffle::copy_element(const simd_element element, const machine_register result, const shuffle_pattern &pattern) const {
        const uint32_t count = vector_elements::get_count(element);
        const auto source = processor_registers::get_part(pattern.first, pattern.positions[0] / count);
        const auto lower = processor_registers::get_part(result, 0);

        p_state.compiler.dup(vector_elements::get_all(element, lower), vector_elements::get_one(element, source, pattern.positions[0] % count));

        if (result.type == machine_type::simd256) {
            //not from the source, which can be the register that has just been changed
            value_operations(p_state).copy(register_pair(result).upper, lower);
        }
    }

    machine_register simd_shuffle::collect_bytes(const shuffle_pattern &pattern, const std::span<const uint8_t> positions) const {
        constexpr uint32_t size = register_pair::register_size;
        const value_operations values(p_state);
        const uint32_t part_count = processor_registers::get_part_count(pattern.first.type);
        std::vector<uint32_t> sources;
        std::array<uint8_t, size> indexes{};
        bool is_copy = true;

        for (size_t index = 0; index < positions.size(); index++) {
            const uint32_t source = positions[index] / size;
            auto place = std::ranges::find(sources, source);

            if (place == sources.end()) {
                place = sources.insert(place, source);
            }

            indexes[index] = static_cast<uint8_t>((place - sources.begin()) * size + positions[index] % size);
            is_copy = is_copy && indexes[index] == index;
        }

        const auto get_source = [&](const uint32_t source) {
            return processor_registers::get_part(source < part_count ? pattern.first : pattern.second, source % part_count);
        };

        const auto result = values.create_register(machine_type::simd128);

        if (is_copy) {
            values.copy(result, get_source(sources[0]));
            return result;
        }

        auto &compiler = p_state.compiler;
        const auto target = vector_elements::get_all(simd_element::i8, result);
        const auto index_register = values.create_register(machine_type::simd128);
        const auto index_elements = vector_elements::get_all(simd_element::i8, index_register);
        simd_operations(p_state).constant(index_register, indexes);
        compiler.tbl(target, vector_elements::get_all(simd_element::i8, get_source(sources[0])), index_elements);

        if (sources.size() == 1) {
            return result;
        }

        //`tbl` can read several registers, but only if they follow each other, and the `Compiler` does not take care of that. `tbx` keeps the bytes of which the index does not fit in its register.
        const auto distance = compiler.new_vec_q().b16();
        compiler.movi(distance, size);

        for (size_t index = 1; index < sources.size(); index++) {
            compiler.sub(index_elements, index_elements, distance);
            compiler.tbx(target, vector_elements::get_all(simd_element::i8, get_source(sources[index])), index_elements);
        }

        return result;
    }

    void simd_shuffle::shuffle(const simd_element element, const machine_register result, const shuffle_pattern &pattern) const {
        const value_operations values(p_state);

        if (pattern.kind == shuffle_kind::copy) {
            values.copy(result, pattern.first);
            return;
        }

        if (pattern.kind == shuffle_kind::one_element) {
            copy_element(element, result, pattern);
            return;
        }

        if (result.type == machine_type::simd128 && (pattern.kind == shuffle_kind::interleave_lower || pattern.kind == shuffle_kind::interleave_upper)) {
            const auto instruction = pattern.kind == shuffle_kind::interleave_lower ? asmjit::a64::Inst::kIdZip1_v : asmjit::a64::Inst::kIdZip2_v;
            p_state.compiler.emit(instruction, vector_elements::get_all(element, result), vector_elements::get_all(element, pattern.first), vector_elements::get_all(element, pattern.second));
            return;
        }

        const auto positions = pattern.get_positions(1);
        std::vector<machine_register> parts;

        for (size_t start = 0; start < positions.size(); start += register_pair::register_size) {
            parts.push_back(collect_bytes(pattern, std::span(positions).subspan(start, register_pair::register_size)));
        }

        //only now, because the result can be one of the values
        for (uint32_t index = 0; index < parts.size(); index++) {
            values.copy(processor_registers::get_part(result, index), parts[index]);
        }
    }
} // shade
