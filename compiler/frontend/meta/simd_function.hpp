//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_FUNCTION_HPP
#define SHADE_SIMD_FUNCTION_HPP

namespace shade {
    /// The built-in functions for SIMD values, such as `simd_sum`. See /docs/language/types/simd.md#functions.
    enum class simd_function {
        none,
        abs,
        all,
        any,
        cast,
        ceil,
        floor,
        load,
        max,
        min,
        round,
        select,
        shuffle,
        sqrt,
        store,
        sum,
        trunc
    };
} // shade

#endif //SHADE_SIMD_FUNCTION_HPP
