//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_DIGEST_HPP
#define SHADE_DIGEST_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

namespace shade {
    /// The hashes that are a standard. Each operating system has its own implementation in `platform`. See /docs/runtime/standard-library/hashing.md#in-c.
    class digest {
        public:
            /// Every operating system counts the bytes with 32 bits. Larger data is passed in parts.
            static constexpr size_t largest_part = std::numeric_limits<uint32_t>::max();

            /// The size of a part makes no difference for the hash. It is only a parameter for tests.
            [[nodiscard]] static std::array<uint8_t, 32> get_sha256(std::span<const uint8_t> bytes, size_t part_size = largest_part);

            [[nodiscard]] static std::array<uint8_t, 64> get_sha512(std::span<const uint8_t> bytes, size_t part_size = largest_part);

            [[nodiscard]] static std::array<uint8_t, 20> get_sha1(std::span<const uint8_t> bytes, size_t part_size = largest_part);

            [[nodiscard]] static std::array<uint8_t, 16> get_md5(std::span<const uint8_t> bytes, size_t part_size = largest_part);
    };
} // shade

#endif //SHADE_DIGEST_HPP
