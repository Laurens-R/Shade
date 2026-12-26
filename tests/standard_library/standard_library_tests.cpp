//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <string>

#include <gtest/gtest.h>

#include <lib/std/native/standard_library.hpp>

#include "../programs/run_source.hpp"

TEST(standard_library, program_that_uses_print) {
    testing::internal::CaptureStdout();
    const auto result = describe_run("@external_host\nfunc print(i32 value);\n\nprint(42);", false, {.add_host_functions = shade::standard_library::add});

    EXPECT_EQ(testing::internal::GetCapturedStdout(), "42\n");
    EXPECT_EQ(result, "exit code 0");
}

TEST(standard_library, program_that_uses_nothing) {
    EXPECT_EQ(describe_run("exit 5;", false, {.add_host_functions = shade::standard_library::add}), "exit code 5");
}
