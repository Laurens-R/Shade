//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <runtime/runtime.hpp>
#include <shared/bytecode/bytecode_function.hpp>

#include "../programs/compiled_source.hpp"

using shade::program_test;
using shade::runtime;
using shade::source_place;

namespace {
    constexpr std::string_view source = "i32 count = 0;\n"
                                        "@test func add() { count++; }\n"
                                        "@test func divide() { count = count / (count - 1); }\n"
                                        "@test func leave() { exit 7; }\n"
                                        "@preserve func get_count() -> i32 { return count; }\n"
                                        "func main() { count = 100; }";

    void load(runtime &runtime, const std::string_view text, const bool is_debug_build, const bool is_test_build = true) {
        const auto loaded = runtime.load(compile_source(text, is_debug_build, is_test_build));
        ASSERT_TRUE(loaded) << loaded.error().front().text;
    }

    void expect_logic_error(const std::function<void()> &function, const std::string_view text) {
        try {
            function();
            ADD_FAILURE() << "There is no exception.";
        } catch (const std::logic_error &error) {
            EXPECT_EQ(std::string_view(error.what()), text);
        }
    }

    /// The places of the checks that have called `report`.
    std::vector<source_place> places;

    void report(runtime &runtime, const bool value) {
        if (!value) {
            places.push_back(runtime.get_call_position());
        }
    }
}

//see /docs/runtime/testing.md#running-the-tests-of-a-file
TEST(program_tests, list) {
    for (const bool is_debug_build : {true, false}) {
        SCOPED_TRACE(is_debug_build);
        runtime tested;
        EXPECT_TRUE(tested.get_tests().empty());
        load(tested, source, is_debug_build);
        EXPECT_EQ(tested.get_tests(), (std::vector<program_test>{{.path = "add", .place = {.file = "main.shade", .line = 2}}, {.path = "divide", .place = {.file = "main.shade", .line = 3}}, {.path = "leave", .place = {.file = "main.shade", .line = 4}}}));

        runtime ordinary;
        load(ordinary, source, is_debug_build, false);
        EXPECT_TRUE(ordinary.get_tests().empty());
    }
}

//`main` does not run, and the tests share the variables
TEST(program_tests, tests_that_finish) {
    for (const bool is_debug_build : {true, false}) {
        SCOPED_TRACE(is_debug_build);
        runtime runtime;
        load(runtime, source, is_debug_build);
        ASSERT_EQ(runtime.run().value(), 0);
        runtime.run_test(0);
        runtime.run_test(0);
        EXPECT_EQ(runtime.find_function<int32_t()>("get_count").value()(), 2);
        runtime.run_test(1);
        EXPECT_EQ(runtime.end().value(), 0);
    }
}

TEST(program_tests, runtime_error) {
    runtime runtime;
    load(runtime, source, true);
    ASSERT_EQ(runtime.run().value(), 0);
    runtime.run_test(0);

    //the second time, the program has ended already
    for (const size_t number : {1, 0}) {
        try {
            runtime.run_test(number);
            ADD_FAILURE() << "There is no exception.";
        } catch (const shade::runtime_error &error) {
            EXPECT_EQ(std::string_view(error.what()), "main.shade:3: An integer is divided by zero.");
        }
    }
}

TEST(program_tests, exit) {
    runtime runtime;
    load(runtime, source, true);
    ASSERT_EQ(runtime.run().value(), 0);

    try {
        runtime.run_test(2);
        ADD_FAILURE() << "There is no exception.";
    } catch (const shade::program_exit &exit) {
        EXPECT_EQ(exit.get_code(), 7);
    }

    EXPECT_EQ(runtime.end().value(), 7);
}

TEST(program_tests, wrong_use) {
    runtime runtime;
    expect_logic_error([&] { runtime.run_test(0); }, "runtime: this needs a program that has been loaded.");
    load(runtime, source, true);
    expect_logic_error([&] { runtime.run_test(0); }, "runtime: a function of the program can only be called after `run` has started.");
    ASSERT_EQ(runtime.run().value(), 0);
    expect_logic_error([&] { runtime.run_test(3); }, "runtime: the program has no test with the number 3.");
    ASSERT_EQ(runtime.end().value(), 0);
    expect_logic_error([&] { runtime.run_test(0); }, "runtime: a function of the program cannot be called after `end`.");
}

TEST(program_tests, test_during_the_program) {
    runtime runtime;
    runtime.add_function<+[](shade::runtime &running) { running.run_test(0); }>("run_first");
    load(runtime, "@external_host func run_first();\n@test func first() { }\n@test func second() { run_first(); }", true);
    ASSERT_EQ(runtime.run().value(), 0);

    try {
        runtime.run_test(1);
        ADD_FAILURE() << "There is no exception.";
    } catch (const shade::runtime_error &error) {
        EXPECT_EQ(std::string_view(error.what()), "main.shade:3: runtime: `run_test` cannot be used while the program runs.");
    }
}

TEST(program_tests, position_in_another_build) {
    runtime runtime;
    load(runtime, source, true, false);
    expect_logic_error([&] { (void) runtime.get_call_position(); }, "runtime: `get_call_position` needs a test build.");
}

//see /docs/runtime/testing.md#position-of-a-check. The tests of `std::testing` also do this in a release build
TEST(program_tests, position_of_a_check) {
    places.clear();
    auto program = compile_source("@external_host func report(bool value);\n"
                                  "func check(bool value) { report(value); }\n"
                                  "func helper(i32 value) {\n"
                                  "check(value == 1); }\n"
                                  "check(false);\n"
                                  "@test func f() {\n"
                                  "check(true);\n"
                                  "check(false); helper(1);\n"
                                  "helper(2);\n"
                                  "check(false); }",
                                  true, true);
    const auto check = std::ranges::find(program.functions, "check", &shade::bytecode_function::name);
    ASSERT_NE(check, program.functions.end());
    //as the compiler does for the functions of `std::testing`
    check->reports_at_caller = true;
    runtime runtime;
    runtime.add_function<&report>("report");
    ASSERT_TRUE(runtime.load(program));
    ASSERT_EQ(runtime.run().value(), 0);
    runtime.run_test(0);
    EXPECT_EQ(places, (std::vector<source_place>{{.file = "main.shade", .line = 5}, {.file = "main.shade", .line = 8}, {.file = "main.shade", .line = 4}, {.file = "main.shade", .line = 10}}));
}
