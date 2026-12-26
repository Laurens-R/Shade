//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstddef>
#include <string>

#include <gtest/gtest.h>

#include <compiler/frontend/compiler.hpp>
#include <runtime/runtime.hpp>

#include "run_source.hpp"

TEST(runtime_error_programs, division_by_zero_of_every_type) {
    for (const std::string type : {"u8", "i8", "u16", "i16", "u32", "i32", "u64", "i64"}) {
        for (const std::string operation : {"/", "%"}) {
            expect_runtime_error(type + " a = 10;\n" + type + " b = 0;\n" + type + " c = a " + operation + " b;\nexit 1;", "main.shade:3: An integer is divided by zero.");
            expect_runtime_error(type + " a = 10;\n" + type + " b = 0;\n\na " + operation + "= b;\nexit 1;", "main.shade:4: An integer is divided by zero.");
        }
    }
}

TEST(runtime_error_programs, parts_of_the_error) {
    const auto program = shade::compiler().compile_from_source("i32 a = 0;\ni32 b = 1 / a;", {.source_name = "main.shade"});
    ASSERT_TRUE(program.has_value());
    shade::runtime runtime;
    ASSERT_TRUE(runtime.load(*program).has_value());

    const auto result = runtime.run();
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().get_text(), "An integer is divided by zero.");
    EXPECT_EQ(result.error().get_file(), "main.shade");
    EXPECT_EQ(result.error().get_line(), 2);
}

TEST(runtime_error_programs, source_without_a_name) {
    const auto program = shade::compiler().compile_from_source("i32 a = 0;\ni32 b = 1 / a;");
    ASSERT_TRUE(program.has_value());
    shade::runtime runtime;
    ASSERT_TRUE(runtime.load(*program).has_value());

    const auto result = runtime.run();
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(std::string(result.error().what()), "line 2: An integer is divided by zero.");
}

TEST(runtime_error_programs, only_the_lowest_bits_of_the_divisor_are_zero) {
    expect_exit_code_of_statements("i64 a = 8589934592; i64 b = 4294967296; exit a / b == 2;", 1);
    expect_exit_code_of_statements("i32 a = 1000; i32 b = 256; exit a % b;", 232);
    expect_runtime_error("i32 a = 1000;\ni32 b = 256;\nexit a / u8(b);", "main.shade:3: An integer is divided by zero.");
}

TEST(runtime_error_programs, division_by_zero_in_main) {
    expect_runtime_error("func main() {\n    i32 a = 10;\n    i32 b = 0;\n    a = 5;\n    exit a / b;\n}", "main.shade:5: An integer is divided by zero.");
}

TEST(runtime_error_programs, division_by_zero_in_a_called_function) {
    expect_runtime_error(R"(func divide(i32 a, i32 b) -> i32 {
    i32 c = a;
    return c / b;
}

func calculate(i32 x) -> i32 {
    return divide(10, x) + divide(10, x - 1);
}

i32 first = calculate(5);
i32 second = calculate(1);
exit first + second;)", "main.shade:3: An integer is divided by zero.");
}

TEST(runtime_error_programs, division_by_zero_in_a_generic_function) {
    expect_runtime_error("func divide<T>(T a, T b) -> T {\n    T c = a;\n    return c / b;\n}\n\nu8 x = divide<u8>(5, 1);\nexit divide<i32>(5, 0);", "main.shade:3: An integer is divided by zero.");
}

TEST(runtime_error_programs, division_by_zero_in_a_module) {
    expect_runtime_error("i32 zero = 0;\n\nmodule m {\n    i32 a = 1;\n    i32 b = a / zero;\n}", "main.shade:5: An integer is divided by zero.");
}

TEST(runtime_error_programs, division_by_zero_after_many_correct_lines) {
    std::string source = "i32 one = 1;\ni32 zero = 0;\ni32 total = 0;\n";

    for (size_t index = 0; index < 1000; ++index) {
        source += "total += 6 / one;\n";
    }

    expect_exit_code(source + "exit total;", 6000);
    expect_runtime_error(source + "total += 6 / zero;\nexit total;", "main.shade:1004: An integer is divided by zero.");
}

TEST(runtime_error_programs, division_by_zero_in_a_loop) {
    expect_runtime_error("i32 total = 0;\nfor (i32 i = 5; i > -5; --i) {\n    total += 1;\n    total += 100 / i;\n}\nexit total;", "main.shade:4: An integer is divided by zero.");
    expect_runtime_error("i32 zero = 0;\nwhile (true) {\n    zero = zero;\n    if (5 / zero > 1) {\n        exit 1;\n    }\n}", "main.shade:4: An integer is divided by zero.");
}

TEST(runtime_error_programs, division_of_which_the_result_is_not_used) {
    expect_runtime_error("func test(i32 b) {\n    i32 a = 10;\n    i32 c = a / b;\n}\n\ntest(0);\nexit 1;", "main.shade:3: An integer is divided by zero.");
    expect_runtime_error("i32 a = 10;\ni32 b = 0;\na / b;\nexit 1;", "main.shade:3: An integer is divided by zero.");
}

TEST(runtime_error_programs, division_by_zero_in_the_order_of_evaluation) {
    const std::string functions = "func stop() -> i32 { exit 5; }\ni32 a = 1;\ni32 zero = 0;\n";
    expect_runtime_error(functions + "exit a / zero + stop();", "main.shade:4: An integer is divided by zero.");
    expect_exit_code(functions + "exit stop() + a / zero;", 5);
}

TEST(runtime_error_programs, calls_that_are_too_deep) {
    expect_runtime_error("func endless(i32 x) -> i32 {\n    i32 y = x + 1;\n    return endless(y) + 1;\n}\n\nexit endless(0);", "main.shade:3: There is no room left for another call.");
    expect_runtime_error("func endless() {\n\n    endless();\n}\n\nfunc main() {\n    endless();\n}", "main.shade:3: There is no room left for another call.");
}

//see /docs/language/readme.md#error-states
TEST(runtime_error_programs, expression_over_several_lines) {
    expect_runtime_error("i32 zero = 0;\ni32 a = 1 +\n    2 +\n    10\n    / zero;", "main.shade:5: An integer is divided by zero.");
    expect_runtime_error("func add(i32 a, i32 b) -> i32 { return a + b; }\ni32 zero = 0;\nexit add(\n    1,\n    2 / zero\n);", "main.shade:5: An integer is divided by zero.");
    expect_runtime_error("func endless(i32 a) -> i32 {\n    return a +\n        endless(\n            a\n        );\n}\nexit endless(1);", "main.shade:3: There is no room left for another call.");
}
