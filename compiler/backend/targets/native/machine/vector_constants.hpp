//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_VECTOR_CONSTANTS_HPP
#define SHADE_VECTOR_CONSTANTS_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <set>
#include <span>

namespace shade {
    /// The SIMD values that generated code loads from memory, each of them once. See /docs/compiler/code-generation/simd.md#constants-in-memory.
    class vector_constants {
        private:
            static constexpr size_t p_largest_size = 32;

            struct alignas(p_largest_size) aligned_bytes {
                std::array<uint8_t, p_largest_size> bytes{};

                auto operator<=>(const aligned_bytes &) const = default;
            };

            /// A set never moves its values, so their addresses stay the same.
            std::set<aligned_bytes> p_values;

        public:
            /// Where the 16 or 32 bytes are, as long as this object exists.
            [[nodiscard]] uint64_t get_address(std::span<const uint8_t> bytes);
    };
} // shade

#endif //SHADE_VECTOR_CONSTANTS_HPP
