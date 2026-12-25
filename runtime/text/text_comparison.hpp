//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_TEXT_COMPARISON_HPP
#define SHADE_TEXT_COMPARISON_HPP

#include <cstdint>

#include "stored_string.hpp"

namespace shade {
    /// Compares two texts. See /docs/compiler/code-generation/strings.md#comparing.
    class text_comparison {
        public:
            /// Null is only equal to null.
            [[nodiscard]] static bool are_equal(const stored_string &left, const stored_string &right);
            /// Negative if the left text is less, 0 if both are equal, and otherwise positive. Neither can be null.
            [[nodiscard]] static int32_t compare(const stored_string &left, const stored_string &right);
    };
} // shade

#endif //SHADE_TEXT_COMPARISON_HPP
