//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_BLOCK_HEADER_HPP
#define SHADE_BLOCK_HEADER_HPP

#include <cstddef>
#include <cstdint>

#include <shared/limits.hpp>

namespace shade {
    class runtime;

    /// What is directly in front of each value with its own memory. In a debug build, its origin is in front of this. See /docs/runtime/memory.md#blocks.
    struct block_header {
        runtime *owner = nullptr;

        union {
            uint64_t size = 0;
            /// While the block is released.
            uint64_t remaining_steps;
        };

        union {
            block_header *previous = nullptr;
            /// While the block is released.
            uint64_t step_function;
        };

        /// The next block that is in use, or that must be released.
        block_header *next = nullptr;

        [[nodiscard]] uint64_t get_value() const {
            return reinterpret_cast<uint64_t>(this + 1);
        }

        /// The address must be that of a value with its own memory.
        static block_header *find(const uint64_t value) {
            return reinterpret_cast<block_header *>(value) - 1;
        }
    };

    /// The file and line that created a block, directly in front of its header.
    using block_origin = uint64_t;

    /// The room in front of the header in a debug build. It is larger than the origin, so that the value stays aligned.
    inline constexpr size_t origin_room = limits::maximum_alignment;

    static_assert(sizeof(block_header) == 32 && sizeof(block_header) % limits::maximum_alignment == 0, "The value after the header must be aligned.");
    static_assert(sizeof(block_origin) <= origin_room, "The origin must fit in front of the header.");
} // shade

#endif //SHADE_BLOCK_HEADER_HPP
