//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <cerrno>
#include <cstdint>
#include <filesystem>
#include <system_error>

#include <gtest/gtest.h>

#include <lib/std/native/error_codes.hpp>
#include <lib/std/native/system_errors.hpp>

using shade::system_errors;
namespace error_codes = shade::error_codes;

TEST(system_errors, codes) {
    const auto get_code = [](const std::errc error) { return system_errors::get_code(std::make_error_code(error)); };

    EXPECT_EQ(get_code(std::errc::no_such_file_or_directory), error_codes::not_found);
    EXPECT_EQ(get_code(std::errc::permission_denied), error_codes::access_denied);
    EXPECT_EQ(get_code(std::errc::operation_not_permitted), error_codes::access_denied);
    EXPECT_EQ(get_code(std::errc::read_only_file_system), error_codes::access_denied);
    EXPECT_EQ(get_code(std::errc::file_exists), error_codes::already_exists);
    EXPECT_EQ(get_code(std::errc::not_a_directory), error_codes::not_a_folder);
    EXPECT_EQ(get_code(std::errc::is_a_directory), error_codes::is_a_folder);
    EXPECT_EQ(get_code(std::errc::directory_not_empty), error_codes::folder_not_empty);
    EXPECT_EQ(get_code(std::errc::cross_device_link), error_codes::different_device);
    EXPECT_EQ(get_code(std::errc::no_space_on_device), error_codes::no_space);
    EXPECT_EQ(get_code(std::errc::too_many_files_open), error_codes::too_many_open_files);
    EXPECT_EQ(get_code(std::errc::too_many_files_open_in_system), error_codes::too_many_open_files);
    EXPECT_EQ(get_code(std::errc::device_or_resource_busy), error_codes::in_use);
    EXPECT_EQ(get_code(std::errc::text_file_busy), error_codes::in_use);
    EXPECT_EQ(get_code(std::errc::filename_too_long), error_codes::invalid_path);
    EXPECT_EQ(get_code(std::errc::illegal_byte_sequence), error_codes::invalid_path);
    EXPECT_EQ(get_code(std::errc::io_error), error_codes::other);
}

TEST(system_errors, reasons_of_the_operating_system) {
    //`errno` and the STL give different kinds of errors
    EXPECT_EQ(system_errors::get_code(std::error_code(ENOENT, std::generic_category())), error_codes::not_found);

    std::error_code error;
    (void) std::filesystem::file_size("shade_file_that_does_not_exist", error);
    EXPECT_EQ(system_errors::get_code(error), error_codes::not_found);
}
