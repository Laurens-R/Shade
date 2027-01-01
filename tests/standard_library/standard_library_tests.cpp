//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <string>

#include <gtest/gtest.h>

#include <lib/std/native/standard_library.hpp>

#include "standard_program.hpp"

TEST(standard_library, no_print_outside_a_module) {
    expect_standard_run("@external_host\nfunc print(i32 value);\nprint(42);", "load errors:\nprint: The host has not registered `print(i32)`.");
}

TEST(standard_library, program_that_uses_nothing) {
    EXPECT_EQ(describe_run("exit 5;", false, {.add_host_functions = shade::standard_library::add}), "exit code 5");
}
