//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_MEMORY_ORIGIN_HPP
#define SHADE_MEMORY_ORIGIN_HPP

#include <cstddef>
#include <cstdint>
#include <string>

namespace shade {
    /// The blocks in use that one line of the source has created.
    struct memory_origin {
        std::string file;
        uint32_t line = 0;
        size_t block_count = 0;
        size_t bytes = 0;

        bool operator==(const memory_origin &) const = default;
    };
} // shade

#endif //SHADE_MEMORY_ORIGIN_HPP
