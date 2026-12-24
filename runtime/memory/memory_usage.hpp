//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_MEMORY_USAGE_HPP
#define SHADE_MEMORY_USAGE_HPP

#include <cstddef>

namespace shade {
    /// The memory of a program. The headers of the blocks and the machine code are not counted.
    struct memory_usage {
        size_t bytes = 0;
        size_t block_count = 0;
        size_t highest_bytes = 0;

        bool operator==(const memory_usage &) const = default;
    };
} // shade

#endif //SHADE_MEMORY_USAGE_HPP
