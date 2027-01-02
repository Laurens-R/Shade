//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_MEMORY_PARTS_HPP
#define SHADE_MEMORY_PARTS_HPP

#include <array>
#include <cstddef>

#include <shared/limits.hpp>

namespace shade {
    /// Bytes that one instruction can load or store.
    struct memory_part {
        size_t distance = 0;
        /// A power of two.
        size_t size = 0;

        bool operator==(const memory_part &) const = default;
    };

    inline constexpr size_t largest_copied_part = 16;
    /// Smaller than that of a copy, so that all parts can store one integer register with 0.
    inline constexpr size_t largest_cleared_part = 8;
    /// Those of the largest size that is cleared. A copy never has more.
    inline constexpr size_t maximum_memory_part_count = (limits::maximum_inline_copy_size + largest_cleared_part - 1) / largest_cleared_part;

    /// The parts in which a small size is copied or cleared, from the first byte to the last one. Only the last part can overlap the one before it. See /docs/compiler/code-generation/backend.md#copying-and-clearing-memory.
    class memory_parts {
        private:
            std::array<memory_part, maximum_memory_part_count> p_parts{};
            size_t p_count = 0;

            memory_parts(size_t size, size_t largest_part);

        public:
            /// Whether the size is small enough to be divided.
            [[nodiscard]] static bool is_possible(size_t size);

            [[nodiscard]] static memory_parts create_for_copy(size_t size);
            [[nodiscard]] static memory_parts create_for_clear(size_t size);

            [[nodiscard]] const memory_part *begin() const;
            [[nodiscard]] const memory_part *end() const;
    };
} // shade

#endif //SHADE_MEMORY_PARTS_HPP
