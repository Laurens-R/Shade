//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_ARRAY_BOUNDS_HPP
#define SHADE_ARRAY_BOUNDS_HPP

#include <cstdint>

namespace shade {
    /// The use of an element of an array, or a character of a string, in the host.
    struct array_bounds {
        /// Throws the same `runtime_error` as Shade if the array or string is null, or if it has nothing with this index. It has no place, because the host has none.
        static void check(const void *address, uint64_t length, uint64_t index);
    };
} // shade

#endif //SHADE_ARRAY_BOUNDS_HPP
