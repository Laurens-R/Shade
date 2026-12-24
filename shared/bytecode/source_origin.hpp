//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_SOURCE_ORIGIN_HPP
#define SHADE_SOURCE_ORIGIN_HPP

#include <cstdint>
#include <limits>

#include "bytecode_function.hpp"
#include "bytecode_number.hpp"

namespace shade {
    /// A position in the source as one number, so that it fits in the header of a block.
    namespace source_origin {
        constexpr uint64_t pack(const bytecode_position &position) {
            return static_cast<uint64_t>(get_index(position.file)) << std::numeric_limits<uint32_t>::digits | position.line;
        }

        constexpr bytecode_position unpack(const uint64_t origin) {
            return {.file = create_number<file_number>(origin >> std::numeric_limits<uint32_t>::digits), .line = static_cast<uint32_t>(origin)};
        }
    } // source_origin
} // shade

#endif //SHADE_SOURCE_ORIGIN_HPP
