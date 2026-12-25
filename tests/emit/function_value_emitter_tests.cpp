//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "emitted_source.hpp"

//see /docs/compiler/code-generation/functions-as-values.md
namespace {
    constexpr std::string_view functions = "func one() { } func two() { } func same<T>(T x) -> T { return x; }\n";

    void expect_test(const std::string_view parameters, const std::string_view body, const std::string_view code) {
        expect_code(std::string(functions) + "func test(" + std::string(parameters) + ") { " + std::string(body) + " }", "test", code);
    }
}

TEST(function_value_emitter, name_of_a_function) {
    expect_test("", "ref func() f := two;", R"(  block 0:
    %0 = slot_address 0
    %1 = function_address 1
    %2 = constant address 0
    store address %0, 0, %1
    store address %0, 8, %2
    return
)");
    expect_test("", "ref func(i32) -> i32 f := same<i32>;", R"(  block 0:
    %0 = slot_address 0
    %1 = function_address 3
    %2 = constant address 0
    store address %0, 0, %1
    store address %0, 8, %2
    return
)");
}

TEST(function_value_emitter, null) {
    expect_test("", "ref func() f := null;", R"(  block 0:
    %0 = slot_address 0
    %1 = constant address 0
    %2 = constant address 0
    store address %0, 0, %1
    store address %0, 8, %2
    return
)");
    expect_test("", "ref func() f;", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i64 16
    clear_memory %0, %1
    return
)");
}

TEST(function_value_emitter, value_from_a_place) {
    expect_test("ref func() a", "ref func() b := a;", R"(  block 0 (%0: address, %1: address):
    %2 = slot_address 0
    store address %2, 0, %0
    store address %2, 8, %1
    %3 = slot_address 1
    %4 = slot_address 0
    %5 = load address %4, 0
    %6 = load address %4, 8
    store address %3, 0, %5
    store address %3, 8, %6
    return
)");
}

TEST(function_value_emitter, result_of_a_call) {
    expect_code("func get() -> ref func() { return null; }\nfunc test() -> ref func() { return get(); }", "test", R"(  block 0:
    %0, %1 = call 0 at 0:2
    return %0, %1
)");
}

TEST(function_value_emitter, conditional_expression) {
    expect_test("bool c", "ref func() f := c ? one : null;", R"(  block 0 (%0: bool):
    %1 = slot_address 0
    store bool %1, 0, %0
    %2 = slot_address 1
    %3 = slot_address 0
    %4 = load bool %3, 0
    branch %4, block 1, block 2

  block 1:
    %7 = function_address 0
    %8 = constant address 0
    jump block 3(%7, %8)

  block 2:
    %9 = constant address 0
    %10 = constant address 0
    jump block 3(%9, %10)

  block 3 (%5: address, %6: address):
    store address %2, 0, %5
    store address %2, 8, %6
    return
)");
}

TEST(function_value_emitter, move_leaves_null_in_a_field) {
    expect_code("struct s { ref func() f; }\nfunc test(ref s a) -> ref func() { ref func() b <- a.f; return b; }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 1
    %4 = slot_address 0
    %5 = load address %4, 0
    check_null %5 at 0:2
    %6 = offset_address %5, 0
    %7 = load address %6, 0
    %8 = load address %6, 8
    %9 = constant i64 16
    clear_memory %6, %9
    store address %3, 0, %7
    store address %3, 8, %8
    %10 = slot_address 1
    %11 = load address %10, 0
    %12 = load address %10, 8
    return %11, %12
)");
}

TEST(function_value_emitter, comparison_of_two_values) {
    expect_code("func test(ref func() a, ref func() b) -> bool {\nreturn a :== b; }", "test", R"(  block 0 (%0: address, %1: address, %2: address, %3: address):
    %4 = slot_address 0
    store address %4, 0, %0
    store address %4, 8, %1
    %5 = slot_address 1
    store address %5, 0, %2
    store address %5, 8, %3
    %6 = slot_address 0
    %7 = load address %6, 0
    %8 = load address %6, 8
    %9 = slot_address 1
    %10 = load address %9, 0
    %11 = load address %9, 8
    %12 = equal address %7, %10
    %13 = constant bool false
    branch %12, block 1, block 2(%13)

  block 1:
    %15 = equal address %8, %11
    jump block 2(%15)

  block 2 (%14: bool):
    return %14
)");
    expect_code("func test(ref func() a, ref func() b) -> bool {\nreturn a !== b; }", "test", R"(  block 0 (%0: address, %1: address, %2: address, %3: address):
    %4 = slot_address 0
    store address %4, 0, %0
    store address %4, 8, %1
    %5 = slot_address 1
    store address %5, 0, %2
    store address %5, 8, %3
    %6 = slot_address 0
    %7 = load address %6, 0
    %8 = load address %6, 8
    %9 = slot_address 1
    %10 = load address %9, 0
    %11 = load address %9, 8
    %12 = equal address %7, %10
    %13 = constant bool true
    branch %12, block 1, block 2(%13)

  block 1:
    %15 = not_equal address %8, %11
    jump block 2(%15)

  block 2 (%14: bool):
    return %14
)");
}

TEST(function_value_emitter, only_the_call_address_is_compared_with_null) {
    expect_code("func test(ref func() a) -> bool {\nreturn a :== null; }", "test", R"(  block 0 (%0: address, %1: address):
    %2 = slot_address 0
    store address %2, 0, %0
    store address %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = load address %3, 8
    %6 = constant address 0
    %7 = constant address 0
    %8 = equal address %4, %6
    return %8
)");
}

TEST(function_value_emitter, value_as_a_bool) {
    expect_code("func test(ref func() a) -> bool {\nreturn !a; }", "test", R"(  block 0 (%0: address, %1: address):
    %2 = slot_address 0
    store address %2, 0, %0
    store address %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = load address %3, 8
    %6 = constant address 0
    %7 = not_equal address %4, %6
    %8 = logical_not %7
    return %8
)");
}

TEST(function_value_emitter, elements_of_a_loop) {
    expect_code("func test(ref func()[] a) {\nforeach (ref func() f in a) { } }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = slot_address 2
    %5 = constant i64 0
    store i64 %4, 0, %5
    jump block 1

  block 1:
    %6 = load i64 %4, 0
    %7 = load address %3, 0
    %8 = load i64 %3, 8
    check_null %7 at 0:2
    %9 = less_unsigned i64 %6, %8
    branch %9, block 2, block 4

  block 2:
    %10 = element_address %7, %6, 16
    %11 = slot_address 1
    %12 = load address %10, 0
    %13 = load address %10, 8
    store address %11, 0, %12
    store address %11, 8, %13
    jump block 3

  block 3:
    %14 = constant i64 1
    %15 = add i64 %6, %14
    store i64 %4, 0, %15
    jump block 1

  block 4:
    return
)");
}

TEST(function_value_emitter, name_of_an_external_function) {
    const emitted_source source("@external_c(library = \"a\")\nref func abs(i32 value) -> i32;\nfunc test() { ref func(i32) -> i32 f := abs; }");
    EXPECT_EQ(source.program.functions.size(), 3);
    EXPECT_EQ(source.describe_code("test"), R"(  block 0:
    %0 = slot_address 0
    %1 = function_address 1
    %2 = constant address 0
    store address %0, 0, %1
    store address %0, 8, %2
    return
)");
    EXPECT_EQ(source.describe("<value of abs>"), R"(function 1 "<value of abs>" (i32) -> i32, reports at the caller
  slot 0: size 4, alignment 4

  block 0 (%0: i32):
    %1 = slot_address 0
    store i32 %1, 0, %0
    %2 = slot_address 0
    %3 = load i32 %2, 0
    %4 = call_external 0, %3 at 0:2
    return %4
)");
}

TEST(function_value_emitter, function_around_an_external_one) {
    //the text for C is released after the call, at the line of the declaration
    EXPECT_EQ(emitted_source("@external_c(library = \"a\")\nref func f(string a) -> i32;\nvar x := f;").describe("<value of f>"), R"(function 0 "<value of f>" (address, i64) -> i32, reports at the caller
  slot 0: size 16, alignment 8

  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = load i64 %3, 8
    %6 = call_external 0, %4 at 0:2
    %7 = slot_address 0
    %8 = load address %7, 0
    call 2, %8 at 0:2
    return %6
)");
    //the host releases it, so an empty text is left behind
    EXPECT_EQ(emitted_source("@external_host\nfunc f(const string a);\nvar x := f;").describe("<value of f>"), R"(function 0 "<value of f>" (address, i64), reports at the caller
  slot 0: size 16, alignment 8

  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = load i64 %3, 8
    %6 = constant address 0
    store address %3, 0, %6
    call_external 0, %4, %5 at 0:2
    %7 = slot_address 0
    %8 = load address %7, 0
    call 2, %8 at 0:2
    return
)");
    //the check of the result is in it as well
    EXPECT_EQ(emitted_source("enum i32 color { red }\n@external_host\nfunc f() -> color;\nvar x := f;").describe("<value of f>"), R"(function 0 "<value of f>" () -> i32, reports at the caller

  block 0:
    %0 = call_external 0 at 0:3
    %1 = constant i32 0
    %2 = equal i32 %0, %1
    check %2, no_enum_name at 0:3
    return %0
)");
}

TEST(function_value_emitter, function_around_an_external_one_is_not_for_the_host) {
    const emitted_source source("@external_host\nfunc draw();\nfunc test() { ref func() f := draw; }");
    ASSERT_EQ(source.program.callable_functions.size(), 1);
    EXPECT_EQ(source.program.callable_functions.front().declaration.path, "test");
}
