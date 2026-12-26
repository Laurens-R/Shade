//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>

#include <gtest/gtest.h>
#include <process.h>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <shared/runtime/embedded_program.hpp>

#include "../../executable_copy.hpp"

using shade::embedded_program;
using shade::embedded_program_add_error;

namespace {
    /// Returns the exit code, or -1 if the program cannot be started.
    intptr_t run(const executable_copy &executable) {
        return _wspawnl(_P_WAIT, executable.path.c_str(), L"game", nullptr);
    }
}

TEST(embedded_program_windows, empty_bytecode) {
    const executable_copy executable;
    const auto added = embedded_program::add(executable.path, {});
    ASSERT_FALSE(added.has_value());
    EXPECT_EQ(added.error(), embedded_program_add_error::file_cannot_be_written);
    executable.expect_no_bytecode();
}

TEST(embedded_program_windows, copy_starts) {
    const executable_copy executable;
    //wrong use, because there is no file
    EXPECT_EQ(run(executable), 2);
}

TEST(embedded_program_windows, executable_with_bytecode_starts) {
    const executable_copy executable;
    //these bytes are not a bytecode file, which is an error of the program itself
    executable.add(executable_copy::create_bytes(1000));
    EXPECT_EQ(run(executable), 1);
}

TEST(embedded_program_windows, other_resource_added_afterwards) {
    const executable_copy executable;
    const auto bytecode = executable_copy::create_bytes(1001);
    executable.add(bytecode);

    std::array other_resource = {std::byte{1}, std::byte{2}, std::byte{3}};
    const HANDLE update = BeginUpdateResourceW(executable.path.c_str(), FALSE);
    ASSERT_NE(update, nullptr);
    EXPECT_TRUE(UpdateResourceW(update, reinterpret_cast<LPCWSTR>(RT_RCDATA), L"OTHER", MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US), other_resource.data(), static_cast<DWORD>(other_resource.size())));
    ASSERT_TRUE(EndUpdateResourceW(update, FALSE));

    executable.expect_bytecode(bytecode);
}
