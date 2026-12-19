//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_ARRAY_PART_HPP
#define SHADE_ARRAY_PART_HPP

#include <cstdint>

namespace shade {
    /// One pair of brackets after the name of a type: `[]` or `[5]`.
    struct array_part {
        /// The number of elements. Always 0 for a dynamic array, because it is only known at runtime.
        uint64_t size = 0;
        bool is_dynamic = false;

        bool operator==(const array_part &other) const = default;
    };
} // shade

#endif //SHADE_ARRAY_PART_HPP
