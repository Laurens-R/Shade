//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <algorithm>
#include <cstddef>
#include <string>

#include <gtest/gtest.h>

#include <benchmark/source_generator.hpp>

#include "../analysis/analyzed_source.hpp"

using shade::benchmarks::source_generator;

//the code analysis skips code with errors, so its measurement would mean nothing
TEST(source_generator, program_has_no_errors) {
    expect_analysis_errors(source_generator::generate_program(500), "");
}

TEST(source_generator, program_has_the_requested_size) {
    const auto source = source_generator::generate_program(1000);
    const auto line_count = std::ranges::count(source, '\n');
    EXPECT_GE(line_count, 1000);
    EXPECT_LT(line_count, 1200);
}

TEST(source_generator, loops_have_no_errors) {
    expect_analysis_errors(source_generator::generate_loops(2, 1), "");
    expect_analysis_errors(source_generator::generate_loops(2, 8), "");
}

TEST(source_generator, loops_have_the_same_size_for_each_depth) {
    const auto count_tokens = [](const std::string &source) { return analyzed_source{shade::cstring(source)}.tokens.size(); };
    const size_t token_count = count_tokens(source_generator::generate_loops(2, 1));
    EXPECT_EQ(count_tokens(source_generator::generate_loops(2, 4)), token_count);
    EXPECT_EQ(count_tokens(source_generator::generate_loops(2, 8)), token_count);
}
