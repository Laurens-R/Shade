//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "bytecode_file.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include <shared/toolset_version.hpp>

#include "byte_reader.hpp"
#include "byte_writer.hpp"
#include "bytecode_fields.hpp"
#include "bytecode_fingerprint.hpp"
#include "checksum.hpp"

namespace shade {
    namespace {
        /// What every file starts with.
        constexpr std::string_view start_text = "SHADESBC";

        /// Reads the header, so that only the contents remain. Empty if it belongs to these contents and to this build.
        std::optional<bytecode_file_error> find_header_error(byte_reader &reader) {
            if (!std::ranges::equal(reader.read_bytes(start_text.size()), std::as_bytes(std::span(start_text)))) {
                return bytecode_file_error::create_no_bytecode();
            }

            const auto first = reader.read_fixed<uint16_t>();
            const auto second = reader.read_fixed<uint16_t>();
            const auto third = reader.read_fixed<uint32_t>();
            const toolset_version version = {.first = first, .second = second, .third = third};

            //the numbers mean nothing if the file has ended already
            if (reader.has_failed()) {
                return bytecode_file_error::create_damaged();
            }

            if (version != current_toolset_version) {
                return bytecode_file_error::create_other_version(version);
            }

            const auto fingerprint = reader.read_fixed<uint64_t>();

            if (reader.has_failed()) {
                return bytecode_file_error::create_damaged();
            }

            if (fingerprint != bytecode_fingerprint::calculate()) {
                return bytecode_file_error::create_other_build();
            }

            const auto size = reader.read_fixed<uint64_t>();
            const auto checksum = reader.read_fixed<uint64_t>();
            const auto contents = reader.get_remaining_bytes();

            if (reader.has_failed() || size != contents.size() || checksum != calculate_checksum(contents)) {
                return bytecode_file_error::create_damaged();
            }

            return std::nullopt;
        }
    }

    std::vector<std::byte> bytecode_file::write(const bytecode_program &program) {
        byte_writer contents;
        bytecode_fields(contents).exchange(program);

        byte_writer file;
        file.write_bytes(std::as_bytes(std::span(start_text)));
        file.write_fixed(current_toolset_version.first);
        file.write_fixed(current_toolset_version.second);
        file.write_fixed(current_toolset_version.third);
        file.write_fixed(bytecode_fingerprint::calculate());
        file.write_fixed(uint64_t{contents.get_bytes().size()});
        file.write_fixed(calculate_checksum(contents.get_bytes()));
        file.write_bytes(contents.get_bytes());

        return file.take_bytes();
    }

    std::expected<bytecode_program, bytecode_file_error> bytecode_file::read(const std::span<const std::byte> bytes) {
        byte_reader reader(bytes);

        if (auto error = find_header_error(reader)) {
            return std::unexpected(std::move(*error));
        }

        bytecode_program program;
        bytecode_fields(reader).exchange(program);

        if (reader.has_failed() || !reader.get_remaining_bytes().empty()) {
            return std::unexpected(bytecode_file_error::create_damaged());
        }

        return program;
    }
} // shade
