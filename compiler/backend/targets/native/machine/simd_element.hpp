//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_ELEMENT_HPP
#define SHADE_SIMD_ELEMENT_HPP

#include <cstdint>

namespace shade {
    /// The type of the elements of a SIMD value in the machine layer. Integers have no sign of their own.
    enum class simd_element : uint8_t {
        i8,
        i16,
        i32,
        i64,
        f32,
        f64
    };

    constexpr bool is_floating_point(const simd_element element) {
        return element == simd_element::f32 || element == simd_element::f64;
    }

    constexpr uint32_t get_bit_count(const simd_element element) {
        switch (element) {
            case simd_element::i8:
                return 8;
            case simd_element::i16:
                return 16;
            case simd_element::i32:
            case simd_element::f32:
                return 32;
            case simd_element::i64:
            case simd_element::f64:
                return 64;
        }

        return 0;
    }
} // shade

#endif //SHADE_SIMD_ELEMENT_HPP
