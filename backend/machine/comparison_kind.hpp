//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_COMPARISON_KIND_HPP
#define SHADE_COMPARISON_KIND_HPP

#include <cstdint>

namespace shade {
    /// How two integers are compared.
    enum class integer_comparison : uint8_t {
        equal,
        not_equal,
        less_signed,
        less_equal_signed,
        less_unsigned,
        less_equal_unsigned
    };

    /// How two floating-point numbers are compared. With NaN, only `not_equal` is true.
    enum class float_comparison : uint8_t {
        equal,
        not_equal,
        less,
        less_equal
    };
} // shade

#endif //SHADE_COMPARISON_KIND_HPP
