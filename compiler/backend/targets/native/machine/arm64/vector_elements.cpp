//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "vector_elements.hpp"

#include <utility>

#include "../machine_type.hpp"
#include "../processor_registers.hpp"

namespace shade {
    uint32_t vector_elements::get_count(const simd_element element) {
        return get_bit_count(machine_type::simd128) / get_bit_count(element);
    }

    asmjit::a64::Vec vector_elements::get_all(const simd_element element, const machine_register value) {
        const auto source = processor_registers::get_vector(value);

        switch (element) {
            case simd_element::i8:
                return source.b16();
            case simd_element::i16:
                return source.h8();
            case simd_element::i32:
            case simd_element::f32:
                return source.s4();
            case simd_element::i64:
            case simd_element::f64:
                return source.d2();
        }

        std::unreachable();
    }

    asmjit::a64::Vec vector_elements::get_one(const simd_element element, const machine_register value, const uint32_t index) {
        const auto source = processor_registers::get_vector(value);

        switch (element) {
            case simd_element::i8:
                return source.b(index);
            case simd_element::i16:
                return source.h(index);
            case simd_element::i32:
            case simd_element::f32:
                return source.s(index);
            case simd_element::i64:
            case simd_element::f64:
                return source.d(index);
        }

        std::unreachable();
    }

    asmjit::a64::Vec vector_elements::get_lowest(const simd_element element, const machine_register value) {
        const auto source = processor_registers::get_vector(value);

        switch (element) {
            case simd_element::i8:
                return source.b();
            case simd_element::i16:
                return source.h();
            case simd_element::i32:
            case simd_element::f32:
                return source.s();
            case simd_element::i64:
            case simd_element::f64:
                return source.d();
        }

        std::unreachable();
    }
} // shade
