//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <runtime/runtime.hpp>

#include "run_source.hpp"

namespace {
    std::vector<int64_t> recorded_values;

    void record(const int64_t value) {
        recorded_values.push_back(value);
    }

    /// Runs a program that gives values to `record`, in a debug and a release build. Both must record the same ones and end in the same way.
    void expect_same_in_both_builds(const std::string_view source, const std::string_view description) {
        SCOPED_TRACE(source);
        const auto complete_source = "@external_host func record(const i64 value);\n" + std::string(source);
        const run_options options = {.add_host_functions = [](shade::runtime &runtime) { runtime.add_function<&record>("record"); }};

        recorded_values.clear();
        EXPECT_EQ(describe_run(complete_source, true, options), description) << "in a debug build";
        const auto debug_values = recorded_values;
        recorded_values.clear();
        EXPECT_EQ(describe_run(complete_source, false, options), description) << "in a release build";
        EXPECT_EQ(recorded_values, debug_values);
    }

    constexpr std::string_view out_of_bounds = "The index is out of bounds.";
}

//what was written before the error is still there, which the destructor shows
TEST(loop_programs, index_that_fails_in_any_round) {
    for (const int32_t length : {0, 1, 3, 4, 7, 8}) {
        for (const std::string_view counter : {"i32 i = 0; i < 8; ++i", "u64 i = 0; i < 8; ++i", "i64 i = 0; i < i64(limit); ++i", "i32 i = 0; i < limit; i += 1"}) {
            const auto source = std::format(R"(struct owner {{ owned i64[] items; destructor() {{ foreach (i64 item in items) {{ record(item); }} }} }}
owner kept;
func fill(i64[] items, i32 limit) {{
    for ({}) {{
        record(i64(i)); items[i] = i64(i) + 1; }}
}}
kept.items := i64[{}];
fill(kept.items, 8);)", counter, length);

            expect_same_in_both_builds(source, length == 8 ? "exit code 0" : std::format("runtime error: main.shade:6: {}", out_of_bounds));
        }
    }
}

TEST(loop_programs, null_is_found_at_the_same_moment) {
    //without a round, nothing uses the array
    for (const int32_t count : {0, 3}) {
        expect_same_in_both_builds(std::format(R"(func sum(const i64[] items, i32 count) -> i64 {{
    i64 total = 0;
    for (i32 i = 0; i < count; ++i) {{
        record(7);
        total += items[i];
    }}
    return total;
}}
i64[] none := null;
record(sum(none, {}));)", count), count == 0 ? "exit code 0" : "runtime error: main.shade:6: A value that is null is used.");
    }

    expect_same_in_both_builds(R"(func sum(const i64[] items) -> i64 {
    i64 total = 0;
    record(1);
    for (u64 i = 0; i < lengthof(items); ++i) { total += items[i]; }
    return total;
}
i64[] none := null;
record(sum(none));)", "runtime error: main.shade:5: A value that is null is used.");
}

//the length is read again before each round
TEST(loop_programs, foreach_that_replaces_its_array) {
    expect_same_in_both_builds(R"(func run() {
    owned i32[] items := { 1, 2, 3, 4 };
    foreach (i32 x in items) { record(i64(x)); items := i32[2]; }
    for (u64 i = 0; i < lengthof(items); ++i) { record(i64(items[i])); items := i32[1]; }
}
run();)", "exit code 0");
}

TEST(loop_programs, indexes_at_the_edges_of_an_array) {
    expect_same_in_both_builds(R"(func run() {
    i64[6] items;
    for (i32 i = 0; i < 5; ++i) { items[i + 1] = items[i] + i64(i); }
    for (i32 i = 1; i < 6; ++i) { items[i - 1] += items[i]; }
    for (i8 i = 0; i < 6; i += 2) { items[i] *= 2; }
    for (i64 i = -2; i < 4; ++i) { items[i + 2] -= i; }
    foreach (i64 item in items) { record(item); }
}
run();)", "exit code 0");
    expect_same_in_both_builds(R"(i64[6] items;
for (i32 i = 0; i < 6; ++i) {
    record(items[i]);
    items[i + 1] = i64(i); }
)", std::format("runtime error: main.shade:5: {}", out_of_bounds));
    expect_same_in_both_builds(R"(i64[6] items;
for (i32 i = 5; i >= 0; --i) { record(i64(i));
    items[i - 1] = i64(i); }
)", std::format("runtime error: main.shade:4: {}", out_of_bounds));
}

TEST(loop_programs, index_that_an_if_has_checked) {
    expect_same_in_both_builds(R"(func get(const i64[] items, u64 index) -> i64 {
    if (index < lengthof(items)) { return items[index]; }
    return -1;
}
owned i64[] items := { 5, 6, 7 };
record(get(items, 0)); record(get(items, 2)); record(get(items, 3)); record(get(items, 18446744073709551615));)", "exit code 0");
}

TEST(loop_programs, grids) {
    expect_same_in_both_builds(R"(func run() {
    i64[5][3] grid;
    for (i32 y = 0; y < 5; ++y) { for (i32 x = 0; x < 3; ++x) { grid[y][x] = i64(y * 10 + x); } }
    i64 total = 0;
    f64 numbers = 0.1;
    for (i32 x = 0; x < 3; ++x) {
        for (i32 y = 0; y < 5; ++y) { total += grid[y][x]; numbers = numbers * 0.5 + f64(grid[y][x]); }
    }
    record(total);
    record(i64(numbers * 1000000.0));
}
run();)", "exit code 0");
}
