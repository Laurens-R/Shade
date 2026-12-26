//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <shared/runtime/embedded_program.hpp>

#include "executable_copy.hpp"

using shade::embedded_program;
using shade::embedded_program_add_error;
using shade::embedded_program_find_error;

namespace {
    void expect_cannot_be_written(const std::filesystem::path &path) {
        const auto added = embedded_program::add(path, executable_copy::create_bytes(100));
        ASSERT_FALSE(added.has_value());
        EXPECT_EQ(added.error(), embedded_program_add_error::file_cannot_be_written);
    }

    void expect_cannot_be_read(const std::filesystem::path &path) {
        const auto found = embedded_program::find(path);
        ASSERT_FALSE(found.has_value());
        EXPECT_EQ(found.error(), embedded_program_find_error::file_cannot_be_read);
    }

    /// Ends the file at different places. It is never read outside its end, and bytecode is never found.
    void expect_nothing_in_a_part_of(const executable_copy &executable) {
        const auto size = std::filesystem::file_size(executable.path);
        const std::vector<uintmax_t> sizes = {size - 1, size - 16, size - 1000, size / 2, 5000, 1000, 100, 64, 40, 33, 32, 31, 4, 3, 0};

        for (const auto part_size : sizes) {
            std::filesystem::resize_file(executable.path, part_size);
            const auto found = embedded_program::find(executable.path);
            EXPECT_FALSE(found.has_value() && found->has_value()) << "size " << part_size;
        }
    }
}

TEST(embedded_program, nothing_in_the_runtime_itself) {
    const executable_copy executable;
    executable.expect_no_bytecode();
}

TEST(embedded_program, finds_the_same_bytes) {
    for (const size_t size : {1, 2, 7, 8, 9, 15, 16, 17, 31, 32, 33, 1000}) {
        const executable_copy executable;
        const auto bytecode = executable_copy::create_bytes(size);
        executable.add(bytecode);
        executable.expect_bytecode(bytecode);
    }
}

TEST(embedded_program, large_bytecode) {
    const executable_copy executable;
    const auto bytecode = executable_copy::create_bytes(5'000'001);
    executable.add(bytecode);
    executable.expect_bytecode(bytecode);
}

TEST(embedded_program, bytecode_that_looks_like_its_own_end) {
    const executable_copy executable;
    std::vector<std::byte> bytecode(8);

    for (const char character : std::string_view("SHADEENDSHADEEND")) {
        bytecode.push_back(static_cast<std::byte>(character));
    }

    executable.add(bytecode);
    executable.expect_bytecode(bytecode);
}

TEST(embedded_program, name_without_extension) {
    const executable_copy executable;
    const auto bytecode = executable_copy::create_bytes(100);
    executable.add(bytecode);

    const auto path = executable.get("game");
    std::filesystem::rename(executable.path, path);
    const auto found = embedded_program::find(path);
    ASSERT_TRUE(found.has_value());
    ASSERT_TRUE(found->has_value());
    EXPECT_EQ(**found, bytecode);
}

TEST(embedded_program, last_bytecode_is_found) {
    const executable_copy executable;
    executable.add(executable_copy::create_bytes(1000));
    const auto bytecode = executable_copy::create_bytes(10);
    executable.add(bytecode);
    executable.expect_bytecode(bytecode);
}

TEST(embedded_program, file_that_is_not_an_executable) {
    const source_folder folder;
    folder.add("text", "This is a text of more than 32 characters, and not an executable.");
    folder.add("end", std::string_view("\1\0\0\0\0\0\0\0SHADEEND", 16));
    folder.add("empty", "");

    for (const std::string_view name : {"text", "end", "empty"}) {
        const auto path = folder.get(name);
        const auto found = embedded_program::find(path);
        ASSERT_TRUE(found.has_value()) << name;
        EXPECT_FALSE(found->has_value()) << name;
        expect_cannot_be_written(path);
    }
}

TEST(embedded_program, part_of_an_executable) {
    const executable_copy executable;
    expect_nothing_in_a_part_of(executable);
}

TEST(embedded_program, part_of_an_executable_with_bytecode) {
    const executable_copy executable;
    executable.add(executable_copy::create_bytes(100));
    expect_nothing_in_a_part_of(executable);
}

TEST(embedded_program, file_that_does_not_exist) {
    const source_folder folder;
    const auto path = folder.get("missing");
    expect_cannot_be_read(path);
    expect_cannot_be_written(path);
    EXPECT_FALSE(std::filesystem::exists(path));
}

TEST(embedded_program, folder) {
    const source_folder folder;
    expect_cannot_be_read(folder.get(""));
    expect_cannot_be_written(folder.get(""));
}

TEST(embedded_program, file_that_is_read_only) {
    const executable_copy executable;
    constexpr auto write_permissions = std::filesystem::perms::owner_write | std::filesystem::perms::group_write | std::filesystem::perms::others_write;
    std::filesystem::permissions(executable.path, write_permissions, std::filesystem::perm_options::remove);

    expect_cannot_be_written(executable.path);
    executable.expect_no_bytecode();

    //Windows cannot remove the file otherwise
    std::filesystem::permissions(executable.path, std::filesystem::perms::owner_write, std::filesystem::perm_options::add);
}
