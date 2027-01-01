//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_SHAPE_HPP
#define SHADE_SIMD_SHAPE_HPP

#include <cstddef>
#include <utility>

#include "bytecode_type.hpp"

namespace shade {
    /// The number of types for the elements, which are the first ones of `bytecode_type`.
    inline constexpr size_t simd_element_type_count = static_cast<size_t>(bytecode_type::f64) + 1;

    /// The properties of a SIMD type. See /docs/compiler/code-generation/simd.md#types-of-a-register.
    struct simd_shape {
        bytecode_type element;
        size_t element_count;
        /// In bytes.
        size_t size;
        /// The type of the result of a comparison, which has integers of the same size.
        bytecode_type mask;

        bool operator==(const simd_shape &) const = default;
    };

    /// The type must be a SIMD type.
    constexpr simd_shape get_simd_shape(const bytecode_type type) {
        const size_t index = std::to_underlying(type) - std::to_underlying(bytecode_type::i8x16);
        const auto element = static_cast<bytecode_type>(index % simd_element_type_count);
        const auto size = get_size(type);
        //the integers of 32 and 64 bits are as far from the floating-point numbers of the same size
        const auto mask = is_floating_point(element) ? static_cast<bytecode_type>(std::to_underlying(type) - (std::to_underlying(bytecode_type::f32) - std::to_underlying(bytecode_type::i32))) : type;

        return {.element = element, .element_count = size / get_size(element), .size = size, .mask = mask};
    }

    /// The type with these elements. The size is that of a SIMD type, in bytes.
    constexpr bytecode_type get_simd_type(const bytecode_type element, const size_t size) {
        const auto first_type = size == get_size(bytecode_type::i8x16) ? bytecode_type::i8x16 : bytecode_type::i8x32;

        return static_cast<bytecode_type>(std::to_underlying(first_type) + std::to_underlying(element));
    }
} // shade

#endif //SHADE_SIMD_SHAPE_HPP
