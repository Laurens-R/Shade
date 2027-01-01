//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_PATH_TEXT_HPP
#define SHADE_PATH_TEXT_HPP

#include <expected>
#include <filesystem>
#include <string>
#include <string_view>

#include "file_error.hpp"

namespace shade {
    /// Converts between the text of a path, which is always UTF-8, and a path of C++. See /docs/runtime/standard-library/filesystem.md#paths.
    class path_text {
        public:
            /// For functions that only work with the text.
            [[nodiscard]] static std::filesystem::path to_path(std::string_view text);
            /// For functions that use the disk. Fails if the operating system would only see a part of the path.
            [[nodiscard]] static std::expected<std::filesystem::path, file_error> to_checked_path(std::string_view text);
            /// Gives a `/` between folders on every platform.
            [[nodiscard]] static std::string get(const std::filesystem::path &path);
    };
} // shade

#endif //SHADE_PATH_TEXT_HPP
