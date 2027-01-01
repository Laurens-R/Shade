//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_FILE_ERROR_HPP
#define SHADE_FILE_ERROR_HPP

#include <cstdint>
#include <string>
#include <string_view>
#include <system_error>

namespace shade {
    /// The failure of something with a path, for `std::files` and `std::filesystem`. See /docs/runtime/standard-library/results.md.
    struct file_error {
        uint32_t code;
        std::string text;

        /// The subject is what the text calls the path, and the action is what could not be done with it. The reason can be empty if it is not known.
        [[nodiscard]] static file_error create(const std::error_code &reason, std::string_view subject, std::string_view path, std::string_view action);
    };
} // shade

#endif //SHADE_FILE_ERROR_HPP
