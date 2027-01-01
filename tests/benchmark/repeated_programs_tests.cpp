//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <benchmark/repeated_programs.hpp>

#include "../programs/run_source.hpp"

namespace {
    /// The result of every repeated program with this in its name.
    std::vector<std::string> run_programs(const std::string_view part_of_name) {
        std::vector<std::string> results;

        for (const auto &program : shade::benchmarks::repeated_programs) {
            if (program.name.contains(part_of_name)) {
                results.push_back(describe_run(std::string(program.source) + "\nexit result;", false));
            }
        }

        return results;
    }
}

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

//otherwise the programs with SIMD would not measure the same calculation
TEST(repeated_programs, simd_programs_give_the_same_result) {
    //each element becomes twice the number that is added: 2 * 10 + 2 * 23
    EXPECT_EQ(run_programs("numbers"), (std::vector<std::string>(4, "exit code 66")));
    //2 * 10 + 2 * 55 + 2 * 3
    EXPECT_EQ(run_programs("points"), (std::vector<std::string>(3, "exit code 136")));
}
