//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_FILE_BYTES_HPP
#define SHADE_FILE_BYTES_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <vector>

#include <shared/bytecode/file/byte_writer.hpp>
#include <shared/bytecode/file/checksum.hpp>

/// The places in the header of a file, see /docs/compiler/code-generation/bytecode-file.md#layout.
constexpr size_t version_place = 8;
constexpr size_t fingerprint_place = 16;
constexpr size_t size_place = 24;
constexpr size_t header_size = 40;

inline std::vector<std::byte> create_bytes(const std::initializer_list<uint8_t> values) {
    std::vector<std::byte> bytes;

    for (const auto value : values) {
        bytes.push_back(std::byte{value});
    }

    return bytes;
}

/// Gives a file with other contents the size and the checksum that belong to them.
inline void correct_header(std::vector<std::byte> &file) {
    const auto contents = std::span<const std::byte>(file).subspan(header_size);
    shade::byte_writer writer;
    writer.write_fixed(uint64_t{contents.size()});
    writer.write_fixed(shade::calculate_checksum(contents));
    std::ranges::copy(writer.get_bytes(), file.begin() + size_place);
}

#endif //SHADE_FILE_BYTES_HPP
