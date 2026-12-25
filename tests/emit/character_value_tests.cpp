//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "emitted_source.hpp"

//how a `char` is stored and used by every emitter, see /docs/compiler/code-generation/strings.md#characters

TEST(character_values, literals) {
    expect_statements("char a = 'b'; char b = '\\u{10FFFF}'; char c = '\\0';", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i32 98
    store i32 %0, 0, %1
    %2 = slot_address 1
    %3 = constant i32 1114111
    store i32 %2, 0, %3
    %4 = slot_address 2
    %5 = constant i32 0
    store i32 %4, 0, %5
    return
)");
}

TEST(character_values, default_type_and_zero_value) {
    expect_statements("var a = 'b'; char b;", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i32 98
    store i32 %0, 0, %1
    %2 = slot_address 1
    %3 = constant i32 0
    store i32 %2, 0, %3
    return
)");
}

//see /docs/language/types/conversions.md#types-of-literals
TEST(character_values, literal_that_is_a_number) {
    expect_statements("u8 a = 'b'; i64 b = 'b'; f32 c = 'b'; f64 d = 'b'; var e = 'a' + 1;", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i8 98
    store i8 %0, 0, %1
    %2 = slot_address 1
    %3 = constant i64 98
    store i64 %2, 0, %3
    %4 = slot_address 2
    %5 = constant f32 98
    store f32 %4, 0, %5
    %6 = slot_address 3
    %7 = constant f64 98
    store f64 %6, 0, %7
    %8 = slot_address 4
    %9 = constant i64 97
    %10 = constant i64 1
    %11 = add i64 %9, %10
    store i64 %8, 0, %11
    return
)");
}

TEST(character_values, comparisons_are_unsigned) {
    const std::string start = R"(  block 0 (%0: i32, %1: i32):
    %2 = slot_address 0
    store i32 %2, 0, %0
    %3 = slot_address 1
    store i32 %3, 0, %1
    %4 = slot_address 0
    %5 = load i32 %4, 0
    %6 = slot_address 1
    %7 = load i32 %6, 0
)";
    const auto expect_comparison = [&start](const std::string_view operation, const std::string_view instruction) {
        expect_code("func test(char a, char b) -> bool { return a " + std::string(operation) + " b; }", "test", start + "    %8 = " + std::string(instruction) + "\n    return %8\n");
    };

    expect_comparison("==", "equal i32 %5, %7");
    expect_comparison("!=", "not_equal i32 %5, %7");
    expect_comparison("<", "less_unsigned i32 %5, %7");
    expect_comparison("<=", "less_equal_unsigned i32 %5, %7");
    expect_comparison(">", "less_unsigned i32 %7, %5");
    expect_comparison(">=", "less_equal_unsigned i32 %7, %5");
}

TEST(character_values, parameter_and_result) {
    const emitted_source source("func test(char a, char b) -> char { return b; }");
    EXPECT_TRUE(source.describe("test").starts_with("function 0 \"test\" (i32, i32) -> i32\n  slot 0: size 4, alignment 4\n  slot 1: size 4, alignment 4\n")) << source.describe("test");
}

TEST(character_values, field_and_element) {
    expect_code("struct part { u8 a; char b; } func test(ref part p, char[] c) { p.b = 'x'; c[1] = 'y'; }", "test", R"(  block 0 (%0: address, %1: i64, %2: address, %3: i64):
    %4 = slot_address 0
    store address %4, 0, %0
    store i64 %4, 8, %1
    %5 = slot_address 1
    store address %5, 0, %2
    store i64 %5, 8, %3
    %6 = slot_address 0
    %7 = load address %6, 0
    check_null %7 at 0:1
    %8 = offset_address %7, 4
    %9 = constant i32 120
    store i32 %8, 0, %9
    %10 = slot_address 1
    %11 = load address %10, 0
    %12 = load i64 %10, 8
    check_null %11 at 0:1
    %13 = constant i64 1
    check_bounds %13, %12 at 0:1
    %14 = element_address %11, %13, 4
    %15 = constant i32 121
    store i32 %14, 0, %15
    return
)");
}

TEST(character_values, constant_becomes_its_value) {
    expect_code("const char a = 'b';\nfunc test() -> char { return a; }", "test", "  block 0:\n    %0 = constant i32 98\n    return %0\n");
}

//an argument for `...` has no type to convert to, so a character literal is a number there
TEST(character_values, literal_for_a_variable_argument_of_c) {
    expect_code("@external_c(library = \"a\") ref func call(i8 a, ...);\nfunc test() { call('a', 'b'); }", "test", R"(  block 0:
    %0 = constant i8 97
    %1 = constant i64 98
    call_external 0, %0, %1 at 0:2
    return
)");
}
