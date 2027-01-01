//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_MACHINE_TYPE_HPP
#define SHADE_MACHINE_TYPE_HPP

#include <cstddef>
#include <cstdint>

namespace shade {
    /// The type of a register in the machine layer. See /docs/compiler/code-generation/machine-layer.md#registers.
    enum class machine_type : uint8_t {
        i8,
        i16,
        i32,
        i64,
        f32,
        f64,
        simd128,
        simd256
    };

    constexpr size_t machine_type_count = static_cast<size_t>(machine_type::simd256) + 1;

    constexpr bool is_floating_point(const machine_type type) {
        return type == machine_type::f32 || type == machine_type::f64;
    }

    constexpr bool is_simd(const machine_type type) {
        return type == machine_type::simd128 || type == machine_type::simd256;
    }

    /// Processors have separate registers for integers on one side, and floating-point numbers and SIMD values on the other.
    constexpr bool uses_vector_register(const machine_type type) {
        return is_floating_point(type) || is_simd(type);
    }

    constexpr uint32_t get_bit_count(const machine_type type) {
        switch (type) {
            case machine_type::i8:
                return 8;
            case machine_type::i16:
                return 16;
            case machine_type::i32:
            case machine_type::f32:
                return 32;
            case machine_type::i64:
            case machine_type::f64:
                return 64;
            case machine_type::simd128:
                return 128;
            case machine_type::simd256:
                return 256;
        }

        return 0;
    }
} // shade

#endif //SHADE_MACHINE_TYPE_HPP
