//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_SOURCE_RANGE_HPP
#define SHADE_SOURCE_RANGE_HPP

#include "source_position.hpp"

namespace shade {
    /// The place of a complete definition in the source. See /docs/compiler/parser/definitions.md#positions-of-definitions.
    struct source_range {
        /// The first token, which can be that of an attribute.
        source_position start;
        /// The last token, such as the closing `}`.
        source_position end;

        bool operator==(const source_range &) const = default;

        /// Not for the range of something that is not in the source.
        [[nodiscard]] bool contains(const source_position &position) const {
            return start <= position && position <= end;
        }
    };
} // shade

#endif //SHADE_SOURCE_RANGE_HPP
