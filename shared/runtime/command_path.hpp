//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_COMMAND_PATH_HPP
#define SHADE_COMMAND_PATH_HPP

#include <filesystem>
#include <string>
#include <string_view>

namespace shade {
    /// The path in an argument of the command, which is UTF-8 on every platform.
    inline std::filesystem::path get_command_path(const std::string_view text) {
        return std::u8string(text.begin(), text.end());
    }

    /// The other way around.
    inline std::string get_command_text(const std::filesystem::path &path) {
        const auto text = path.u8string();

        return {text.begin(), text.end()};
    }
} // shade

#endif //SHADE_COMMAND_PATH_HPP
