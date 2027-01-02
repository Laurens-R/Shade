//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <runtime/owned_reference.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_string.hpp>

#include "random_program.hpp"
#include "run_source.hpp"

namespace {
    /// A program needs much less. Without a limit, a mistake in the generator could use all memory of the computer.
    constexpr size_t maximum_memory = size_t{16} * 1024 * 1024;

    std::vector<std::string> recorded_values;
    const shade::runtime *current_runtime = nullptr;

    /// Also remembers how many blocks the program uses at this moment. The optimizer must not change that either, and a text that is released too early can keep its content for a long time.
    void add_value(const std::string_view value) {
        recorded_values.push_back(std::format("{} with {} blocks", value, current_runtime->get_memory_usage().block_count));
    }

    void record(const int64_t value) {
        add_value(std::to_string(value));
    }

    void record_number(const double value) {
        //the sign of a NaN differs for each processor, and `a` shows every bit of another number
        add_value(std::isnan(value) ? "nan" : std::format("{:a}", value));
    }

    void record_text(const shade::runtime_string value) {
        add_value(value ? value.get_text() : "null");
    }

    /// The struct `object` of each program, which has a destructor in Shade.
    struct host_object {
        int32_t id;
        shade::runtime_string label;
        shade::owned_reference<host_object> next;
    };

    /// Releases what the object owns, and gives it back.
    shade::owned_reference<host_object> pass_object(shade::owned_reference<host_object> value) {
        if (value) {
            value->next.reset();
            add_value(std::format("object {}", value->id));
        }

        return value;
    }

    void add_record_functions(shade::runtime &runtime) {
        current_runtime = &runtime;
        runtime.add_struct<host_object>("object").field<&host_object::id>("id").field<&host_object::label>("label").field<&host_object::next>("next");
        runtime.add_function<&pass_object>("pass_object");
        runtime.add_function<&record>("record");
        runtime.add_function<&record_number>("record_number");
        runtime.add_function<&record_text>("record_text");
    }

    struct program_result {
        std::string description;
        std::vector<std::string> values;

        bool operator==(const program_result &) const = default;
    };

    program_result run_program(const std::string &source, const bool is_debug_build) {
        recorded_values.clear();
        auto description = describe_run(source, is_debug_build, {.memory_limit = maximum_memory, .add_host_functions = add_record_functions});

        return {.description = std::move(description), .values = std::move(recorded_values)};
    }

    /// This error can come at another depth in a release build, see /docs/compiler/optimizer.md#1-calls. Only what happens before it is the same.
    bool calls_are_too_deep(const program_result &result) {
        return result.description.ends_with("There is no room left for another call.");
    }

    /// What a program tells the host and how it ends must not depend on the optimizer. The programs that only differ in this way are the reason for a test of a pass.
    void expect_same_results(const uint64_t first_seed, const size_t count) {
        for (uint64_t seed = first_seed; seed < first_seed + count; ++seed) {
            const auto source = random_program::create(seed);
            const auto expected = run_program(source, true);

            //the generator only makes programs that can run
            ASSERT_TRUE(expected.description.starts_with("exit code") || expected.description.starts_with("runtime error")) << "seed " << seed << ": " << expected.description << "\n" << source;

            const auto result = run_program(source, false);

            if (calls_are_too_deep(expected) || calls_are_too_deep(result)) {
                const size_t count = std::min(result.values.size(), expected.values.size());
                ASSERT_TRUE(std::ranges::equal(std::span(result.values).first(count), std::span(expected.values).first(count))) << "seed " << seed << "\n" << source;
                continue;
            }

            ASSERT_EQ(result.description, expected.description) << "seed " << seed << "\n" << source;
            ASSERT_EQ(result.values, expected.values) << "seed " << seed << "\n" << source;
        }
    }

    constexpr size_t programs_per_test = 40;
    constexpr size_t programs_per_large_test = 5'000;

    class random_programs : public testing::TestWithParam<uint64_t> {
    };
}

TEST_P(random_programs, optimizer_does_not_change_the_result) {
    expect_same_results(GetParam() * programs_per_test, programs_per_test);
}

//takes minutes, so it only runs with `--gtest_also_run_disabled_tests`, after a change to the optimizer
TEST_P(random_programs, DISABLED_optimizer_does_not_change_the_result_of_many_programs) {
    expect_same_results(1'000'000 + GetParam() * programs_per_large_test, programs_per_large_test);
}

INSTANTIATE_TEST_SUITE_P(seeds, random_programs, testing::Range<uint64_t>(0, 12));

TEST(random_program, same_seed_gives_the_same_program) {
    EXPECT_EQ(random_program::create(5), random_program::create(5));
    EXPECT_NE(random_program::create(5), random_program::create(6));
}

//a program that ends early tests almost nothing
TEST(random_program, most_programs_reach_their_end) {
    constexpr size_t program_count = 200;
    size_t error_count = 0;
    size_t value_count = 0;

    for (uint64_t seed = 0; seed < program_count; ++seed) {
        const auto [description, values] = run_program(random_program::create(seed), false);
        error_count += description.starts_with("runtime error") ? 1 : 0;
        value_count += values.size();
    }

    EXPECT_GT(error_count, 0);
    EXPECT_LT(error_count, program_count / 4);
    EXPECT_GT(value_count, 20 * program_count);
}
