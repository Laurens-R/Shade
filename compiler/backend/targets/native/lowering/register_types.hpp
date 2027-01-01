//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_REGISTER_TYPES_HPP
#define SHADE_REGISTER_TYPES_HPP

#include <utility>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/simd_shape.hpp>

#include "../machine/machine_type.hpp"
#include "../machine/simd_element.hpp"

namespace shade {
    /// The type in the machine layer of a register in the bytecode.
    constexpr machine_type get_machine_type(const bytecode_type type) {
        switch (type) {
            case bytecode_type::i8:
            case bytecode_type::boolean:
                return machine_type::i8;
            case bytecode_type::i16:
                return machine_type::i16;
            case bytecode_type::i32:
                return machine_type::i32;
            case bytecode_type::i64:
            case bytecode_type::address:
                return machine_type::i64;
            case bytecode_type::f32:
                return machine_type::f32;
            case bytecode_type::f64:
                return machine_type::f64;
            case bytecode_type::i8x16:
            case bytecode_type::i16x8:
            case bytecode_type::i32x4:
            case bytecode_type::i64x2:
            case bytecode_type::f32x4:
            case bytecode_type::f64x2:
                return machine_type::simd128;
            case bytecode_type::i8x32:
            case bytecode_type::i16x16:
            case bytecode_type::i32x8:
            case bytecode_type::i64x4:
            case bytecode_type::f32x8:
            case bytecode_type::f64x4:
                return machine_type::simd256;
        }

        std::unreachable();
    }

    /// The type of the elements in the machine layer of a SIMD type in the bytecode.
    constexpr simd_element get_simd_element(const bytecode_type type) {
        switch (get_simd_shape(type).element) {
            case bytecode_type::i8: return simd_element::i8;
            case bytecode_type::i16: return simd_element::i16;
            case bytecode_type::i32: return simd_element::i32;
            case bytecode_type::i64: return simd_element::i64;
            case bytecode_type::f32: return simd_element::f32;
            case bytecode_type::f64: return simd_element::f64;
            default: std::unreachable();
        }
    }
} // shade

#endif //SHADE_REGISTER_TYPES_HPP
