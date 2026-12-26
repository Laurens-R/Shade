//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_CHECKSUM_HPP
#define SHADE_CHECKSUM_HPP

#include <cstddef>
#include <cstdint>
#include <span>

namespace shade {
    /// A number that is almost always different if one of the bytes is: FNV-1a of 64 bits.
    constexpr uint64_t calculate_checksum(const std::span<const std::byte> bytes) {
        constexpr uint64_t start = 0xCBF29CE484222325;
        constexpr uint64_t prime = 0x100000001B3;
        uint64_t checksum = start;

        for (const auto byte : bytes) {
            checksum = (checksum ^ std::to_integer<uint64_t>(byte)) * prime;
        }

        return checksum;
    }
} // shade

#endif //SHADE_CHECKSUM_HPP
