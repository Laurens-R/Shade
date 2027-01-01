//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "path_text.hpp"

#include "error_codes.hpp"

namespace shade {
    std::filesystem::path path_text::to_path(const std::string_view text) {
        return {std::u8string(text.begin(), text.end())};
    }

    std::expected<std::filesystem::path, file_error> path_text::to_checked_path(const std::string_view text) {
        //the operating system would stop at this character, and use another file
        if (text.contains('\0')) {
            return std::unexpected(file_error{error_codes::invalid_path, "The path contains a character with the code 0."});
        }

        return to_path(text);
    }

    std::string path_text::get(const std::filesystem::path &path) {
        const auto text = path.generic_u8string();

        return {text.begin(), text.end()};
    }
} // shade
