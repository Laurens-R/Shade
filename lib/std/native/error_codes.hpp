//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_ERROR_CODES_HPP
#define SHADE_ERROR_CODES_HPP

#include <cstdint>

/// The error codes of the standard library. The files in Shade have the same numbers. See /docs/runtime/standard-library/results.md#error-codes.
namespace shade::error_codes {
    //the reasons of the operating system, which several modules share
    inline constexpr uint32_t other = 1;
    inline constexpr uint32_t not_found = 2;
    inline constexpr uint32_t access_denied = 3;
    inline constexpr uint32_t already_exists = 4;
    inline constexpr uint32_t not_a_folder = 5;
    inline constexpr uint32_t is_a_folder = 6;
    inline constexpr uint32_t folder_not_empty = 7;
    inline constexpr uint32_t different_device = 8;
    inline constexpr uint32_t no_space = 9;
    inline constexpr uint32_t too_many_open_files = 10;
    inline constexpr uint32_t in_use = 11;
    inline constexpr uint32_t invalid_path = 12;

    namespace console {
        inline constexpr uint32_t end_of_input = 1000;
    } // console

    namespace files {
        inline constexpr uint32_t invalid_position = 2000;
    } // files

    namespace filesystem {
        inline constexpr uint32_t inside_itself = 3000;
    } // filesystem

    namespace time {
        inline constexpr uint32_t invalid_date = 4000;
        inline constexpr uint32_t invalid_text = 4001;
        inline constexpr uint32_t out_of_range = 4002;
        inline constexpr uint32_t skipped_time = 4003;
    } // time

    namespace crypto {
        inline constexpr uint32_t cannot_decrypt = 6000;
    } // crypto
} // shade::error_codes

#endif //SHADE_ERROR_CODES_HPP
