//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <string>

#include <gtest/gtest.h>

#include <benchmark/repeated_programs.hpp>

#include "../programs/run_source.hpp"

//a program that ends too early, or that gives another result with the optimizer, would measure nothing
TEST(repeated_programs, optimizer_does_not_change_the_result) {
    for (const auto &program : shade::benchmarks::repeated_programs) {
        SCOPED_TRACE(program.name);
        const auto source = std::string(program.source) + "\nif (result == 0) { exit 0; }\nexit 1 + i32(result % 1000);";
        const auto description = describe_run(source, true);

        EXPECT_TRUE(description.starts_with("exit code ")) << description;
        EXPECT_NE(description, "exit code 0");
        EXPECT_EQ(describe_run(source, false), description);
    }
}
