//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_EMBEDDED_PROGRAM_HPP
#define SHADE_EMBEDDED_PROGRAM_HPP

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <span>
#include <vector>

namespace shade {
    /// Why bytecode cannot be added to an executable.
    enum class embedded_program_add_error : uint8_t {
        /// Also if it is not an executable of this platform.
        file_cannot_be_written,
        /// Only on macOS.
        file_cannot_be_signed
    };

    /// Why it is not known which bytecode is in an executable.
    enum class embedded_program_find_error : uint8_t {
        file_cannot_be_read,
        /// There is bytecode, but it is not complete. Also if it is an executable of this platform in which the place of the bytecode cannot be found.
        bytecode_is_damaged
    };

    /// The bytecode inside a standalone executable. Its contents are not checked here. Each operating system has its own implementation in `platform`. See /docs/runtime/standalone-programs.md#the-standalone-executable.
    class embedded_program {
        public:
            /// Changes the file itself, so it must be a copy of `shade-run` that has not been started. After an error, the file cannot be used anymore. The bytecode is never empty, because its file has a header.
            [[nodiscard]] static std::expected<void, embedded_program_add_error> add(const std::filesystem::path &executable, std::span<const std::byte> bytecode);

            /// Returns nothing if there is no bytecode in the file, also if it is not an executable of this platform. In a universal file of macOS, it only looks at the part for the processor of this program.
            [[nodiscard]] static std::expected<std::optional<std::vector<std::byte>>, embedded_program_find_error> find(const std::filesystem::path &executable);
    };
} // shade

#endif //SHADE_EMBEDDED_PROGRAM_HPP
