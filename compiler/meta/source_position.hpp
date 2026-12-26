//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#ifndef SHADE_SOURCE_POSITION_HPP
#define SHADE_SOURCE_POSITION_HPP

#include <compare>
#include <cstdint>

namespace shade {
    /// The line and the column start at 1. Line 0 is an error that has no place in the source, and column 0 is a warning about the bytecode, which only has lines.
    struct source_position {
        /// The number of the part of a file, in the order of the source. See /docs/compiler/source-loading.md#files-and-parts.
        uint32_t part = 0;
        uint32_t line = 0;
        uint32_t column = 0;

        /// A position is smaller if it comes first in the source.
        auto operator<=>(const source_position &) const = default;
    };
} // shade

#endif //SHADE_SOURCE_POSITION_HPP
