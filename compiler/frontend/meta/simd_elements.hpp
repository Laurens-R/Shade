//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_ELEMENTS_HPP
#define SHADE_SIMD_ELEMENTS_HPP

#include <array>

#include "type_definition.hpp"

/// The types of elements for which an operator or function of SIMD exists. See /docs/language/types/simd.md#operators.
namespace shade::simd_elements {
    inline constexpr std::array all = {
        primitive_types::i8, primitive_types::i16, primitive_types::i32, primitive_types::i64,
        primitive_types::u8, primitive_types::u16, primitive_types::u32, primitive_types::u64,
        primitive_types::f32, primitive_types::f64
    };
    inline constexpr std::array all_except_u64 = {
        primitive_types::i8, primitive_types::i16, primitive_types::i32, primitive_types::i64,
        primitive_types::u8, primitive_types::u16, primitive_types::u32,
        primitive_types::f32, primitive_types::f64
    };
    inline constexpr std::array all_except_64_bit_integers = {
        primitive_types::i8, primitive_types::i16, primitive_types::i32,
        primitive_types::u8, primitive_types::u16, primitive_types::u32,
        primitive_types::f32, primitive_types::f64
    };
    inline constexpr std::array with_multiplication = {primitive_types::i16, primitive_types::u16, primitive_types::i32, primitive_types::u32, primitive_types::f32, primitive_types::f64};
    inline constexpr std::array floating_point = {primitive_types::f32, primitive_types::f64};
    inline constexpr std::array integers = {
        primitive_types::i8, primitive_types::i16, primitive_types::i32, primitive_types::i64,
        primitive_types::u8, primitive_types::u16, primitive_types::u32, primitive_types::u64
    };
    inline constexpr std::array unsigned_integers = {primitive_types::u8, primitive_types::u16, primitive_types::u32, primitive_types::u64};
    inline constexpr std::array with_sign = {primitive_types::i8, primitive_types::i16, primitive_types::i32, primitive_types::i64, primitive_types::f32, primitive_types::f64};
    inline constexpr std::array with_absolute_value = {primitive_types::i8, primitive_types::i16, primitive_types::i32, primitive_types::f32, primitive_types::f64};
    inline constexpr std::array with_left_shift = {primitive_types::i16, primitive_types::u16, primitive_types::i32, primitive_types::u32, primitive_types::i64, primitive_types::u64};
    inline constexpr std::array with_right_shift = {primitive_types::i16, primitive_types::u16, primitive_types::i32, primitive_types::u32, primitive_types::u64};
} // shade::simd_elements

#endif //SHADE_SIMD_ELEMENTS_HPP
