//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <expected>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <runtime/runtime.hpp>
#include <shared/runtime/program_runner.hpp>

#include "../../programs/compiled_source.hpp"

using shade::load_error;
using shade::program_runner;

TEST(program_runner, runs_what_was_loaded) {
    const auto program = compile_source("module std { module console { @external_host func print_line(i32 value); } }\nstd::console::print_line(5);\nexit 42;");
    std::ostringstream errors;
    testing::internal::CaptureStdout();
    const auto exit_code = program_runner::run("game.sbc", [&](shade::runtime &runtime) { return runtime.load(program); }, errors);

    EXPECT_EQ(testing::internal::GetCapturedStdout(), "5\n");
    EXPECT_EQ(exit_code, 42);
    EXPECT_EQ(errors.str(), "");
}

TEST(program_runner, all_load_errors) {
    const std::vector<load_error> load_errors = {{.text = "First.", .path = ""}, {.text = "Second.", .path = "game::draw"}};
    std::ostringstream errors;

    EXPECT_EQ(program_runner::run("game.sbc", [&](shade::runtime &) { return std::unexpected(load_errors); }, errors), 1);
    EXPECT_EQ(errors.str(), "game.sbc: error: First.\ngame.sbc: error: `game::draw`: Second.\n");
}
