//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "file_error.hpp"

#include <format>

#include "error_codes.hpp"
#include "system_errors.hpp"

namespace shade {
    file_error file_error::create(const std::error_code &reason, const std::string_view subject, const std::string_view path, const std::string_view action) {
        if (!reason) {
            return {error_codes::other, std::format("The {} `{}` cannot be {}.", subject, path, action)};
        }

        const auto code = system_errors::get_code(reason);

        if (code == error_codes::not_found) {
            return {code, std::format("The {} `{}` does not exist.", subject, path)};
        }

        return {code, std::format("The {} `{}` cannot be {}: {}.", subject, path, action, reason.message())};
    }
} // shade
