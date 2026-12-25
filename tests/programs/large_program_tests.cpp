//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>

#include <gtest/gtest.h>

#include <runtime/runtime.hpp>
#include <runtime/runtime_string.hpp>
#include <shared/utils/cstring.hpp>
#include <shared/utils/number_text.hpp>
#include <shared/utils/unicode.hpp>

#include "run_source.hpp"

namespace {
    std::string printed_text;

    template <typename type>
    void print(const type value) {
        printed_text += shade::number_text::get(value);
        printed_text += '\n';
    }

    void print_character(const char32_t value) {
        shade::cstring text;
        shade::unicode::append_character(text, value);
        printed_text += text.to_std_string_view();
        printed_text += '\n';
    }

    void print_string(const shade::runtime_string value) {
        printed_text += value.get_text();
        printed_text += '\n';
    }

    void add_print_functions(shade::runtime &runtime) {
        runtime.add_function<&print<int32_t>>("print");
        runtime.add_function<&print<double>>("print");
        runtime.add_function<&print<bool>>("print");
        runtime.add_function<&print_character>("print");
        runtime.add_function<&print_string>("print");
    }

    std::string read_program(const std::string &file_name) {
        std::ifstream file(std::string(SHADE_TEST_PROGRAMS_FOLDER) + "/" + file_name, std::ios::binary);

        return {std::istreambuf_iterator(file), std::istreambuf_iterator<char>()};
    }
}

/// A large program that combines all parts of the language. It checks its own results, and prints each one that is wrong with the number of the check.
struct large_program : testing::TestWithParam<bool> {};

TEST_P(large_program, every_check_passes) {
    const auto source = read_program("large_program.shade");
    ASSERT_FALSE(source.empty());

    printed_text.clear();
    EXPECT_EQ(describe_run(source, GetParam(), {.add_host_functions = add_print_functions}), "exit code 0");
    EXPECT_EQ(printed_text, "S\n0.30000000000000004\n-1\ntrue\nall checks passed\n");
}

INSTANTIATE_TEST_SUITE_P(builds, large_program, testing::Bool(), [](const auto &build) { return build.param ? "debug" : "release"; });
