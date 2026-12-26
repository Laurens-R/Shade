//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_EXECUTABLE_BUILDER_HPP
#define SHADE_EXECUTABLE_BUILDER_HPP

#include <cstddef>
#include <expected>
#include <filesystem>
#include <span>
#include <string_view>

namespace shade {
    /// Makes a standalone executable out of `shade-run` and bytecode. See /docs/runtime/standalone-programs.md#the-standalone-executable.
    class executable_builder {
        public:
            /// Replaces the file if it exists. After an error, that file has not changed. Returns the text of the error. The command is the program that runs now, with `shade-run` next to it. The bytecode is a complete bytecode file.
            [[nodiscard]] static std::expected<void, std::string_view> build(const std::filesystem::path &command, const std::filesystem::path &path, std::span<const std::byte> bytecode);
    };
} // shade

#endif //SHADE_EXECUTABLE_BUILDER_HPP
