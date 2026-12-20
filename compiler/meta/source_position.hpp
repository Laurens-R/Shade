//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#ifndef SHADE_SOURCE_POSITION_HPP
#define SHADE_SOURCE_POSITION_HPP

#include <compare>
#include <cstddef>

namespace shade {
    struct source_position {
        size_t line = 0;
        size_t column = 0;

        /// A position is smaller if it comes first in the source.
        auto operator<=>(const source_position &) const = default;
    };
} // shade

#endif //SHADE_SOURCE_POSITION_HPP
