//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "system_errors.hpp"

#include <algorithm>
#include <array>

#include "error_codes.hpp"

namespace shade {
    namespace {
        struct known_error {
            std::errc error;
            uint32_t code;
        };

        constexpr std::array known_errors = {
            known_error{std::errc::no_such_file_or_directory, error_codes::not_found},
            known_error{std::errc::permission_denied, error_codes::access_denied},
            known_error{std::errc::operation_not_permitted, error_codes::access_denied},
            known_error{std::errc::read_only_file_system, error_codes::access_denied},
            known_error{std::errc::file_exists, error_codes::already_exists},
            known_error{std::errc::not_a_directory, error_codes::not_a_folder},
            known_error{std::errc::is_a_directory, error_codes::is_a_folder},
            known_error{std::errc::directory_not_empty, error_codes::folder_not_empty},
            known_error{std::errc::cross_device_link, error_codes::different_device},
            known_error{std::errc::no_space_on_device, error_codes::no_space},
            known_error{std::errc::too_many_files_open, error_codes::too_many_open_files},
            known_error{std::errc::too_many_files_open_in_system, error_codes::too_many_open_files},
            known_error{std::errc::device_or_resource_busy, error_codes::in_use},
            known_error{std::errc::text_file_busy, error_codes::in_use},
            known_error{std::errc::filename_too_long, error_codes::invalid_path},
            known_error{std::errc::illegal_byte_sequence, error_codes::invalid_path},
        };
    }

    uint32_t system_errors::get_code(const std::error_code &error) {
        //the comparison also works for the numbers of Windows, which are not those of `std::errc`
        const auto result = std::ranges::find_if(known_errors, [&](const known_error &known) { return error == known.error; });

        return result == known_errors.end() ? error_codes::other : result->code;
    }
} // shade
