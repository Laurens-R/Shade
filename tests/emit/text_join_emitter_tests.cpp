//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <format>
#include <string>

#include <gtest/gtest.h>

#include <shared/limits.hpp>

#include "emitted_source.hpp"

//see /docs/compiler/code-generation/strings.md#joining
TEST(text_join_emitter, two_strings) {
    expect_code("func test(string a, string b) -> string { return a + b; }", "test", R"(  block 0 (%0: address, %1: i64, %2: address, %3: i64):
    %4 = slot_address 0
    store address %4, 0, %0
    store i64 %4, 8, %1
    %5 = slot_address 1
    store address %5, 0, %2
    store i64 %5, 8, %3
    %6 = slot_address 2
    %7 = slot_address 0
    %8 = load address %7, 0
    %9 = load i64 %7, 8
    store address %6, 0, %8
    store i64 %6, 8, %9
    %10 = slot_address 1
    %11 = load address %10, 0
    %12 = load i64 %10, 8
    store address %6, 16, %11
    store i64 %6, 24, %12
    check_null %8 at 0:1
    %13 = offset_address %8, 18446744073709551600
    %14 = load i64 %13, 8
    check_null %11 at 0:1
    %15 = offset_address %11, 18446744073709551600
    %16 = load i64 %15, 8
    %17 = add i64 %9, %12
    %18 = add i64 %14, %16
    %19 = constant i64 2
    %20 = call_runtime join_texts, %6, %19, %17, %18 at 0:1
    %21 = constant address 0
    %22 = not_equal address %20, %21
    check %22, no_memory_left at 0:1
    %23 = slot_address 1
    %24 = load address %23, 0
    call 2, %24 at 0:1
    %25 = slot_address 0
    %26 = load address %25, 0
    call 2, %26 at 0:1
    return %20, %17
)");
}

TEST(text_join_emitter, constants_next_to_each_other) {
    expect_code("func test(string a) -> string { return \"x\" + 1 + a + \"\" + ('é' + \"z\"); }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 1
    %4 = data_address 0
    store address %3, 0, %4
    %5 = constant i64 2
    store i64 %3, 8, %5
    %6 = data_address 1
    store address %3, 32, %6
    %7 = constant i64 3
    store i64 %3, 40, %7
    %8 = slot_address 0
    %9 = load address %8, 0
    %10 = load i64 %8, 8
    store address %3, 16, %9
    store i64 %3, 24, %10
    check_null %9 at 0:1
    %11 = offset_address %9, 18446744073709551600
    %12 = load i64 %11, 8
    %13 = constant i64 5
    %14 = add i64 %10, %13
    %15 = constant i64 4
    %16 = add i64 %12, %15
    %17 = constant i64 3
    %18 = call_runtime join_texts, %3, %17, %14, %16 at 0:1
    %19 = constant address 0
    %20 = not_equal address %18, %19
    check %20, no_memory_left at 0:1
    %21 = slot_address 0
    %22 = load address %21, 0
    call 2, %22 at 0:1
    return %18, %14
)");
}

TEST(text_join_emitter, loose_texts) {
    expect_code("func test(i32 a, char b) -> string { return a + \"-\" + b; }", "test", R"(  block 0 (%0: i32, %1: i32):
    %2 = slot_address 0
    store i32 %2, 0, %0
    %3 = slot_address 1
    store i32 %3, 0, %1
    %4 = slot_address 2
    %5 = data_address 0
    store address %4, 16, %5
    %6 = constant i64 1
    store i64 %4, 24, %6
    %7 = slot_address 0
    %8 = load i32 %7, 0
    %9 = extend_signed i64 %8
    %10 = slot_address 3
    %11 = call_runtime write_integer, %10, %9 at 0:1
    store address %4, 0, %10
    store i64 %4, 8, %11
    %12 = slot_address 1
    %13 = load i32 %12, 0
    %14 = slot_address 4
    %15 = call_runtime write_character, %14, %13 at 0:1
    %16 = constant i64 1
    store address %4, 32, %14
    store i64 %4, 40, %15
    %17 = add i64 %11, %15
    %18 = add i64 %11, %16
    %19 = constant i64 1
    %20 = add i64 %17, %19
    %21 = constant i64 1
    %22 = add i64 %18, %21
    %23 = constant i64 3
    %24 = call_runtime join_texts, %4, %23, %20, %22 at 0:1
    %25 = constant address 0
    %26 = not_equal address %24, %25
    check %26, no_memory_left at 0:1
    return %24, %20
)");
}

TEST(text_join_emitter, operand_that_can_be_replaced) {
    expect_code("func f() -> string { return null; } func test(string a) { a + f(); }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 1
    %4 = slot_address 0
    %5 = load address %4, 0
    %6 = load i64 %4, 8
    call 3, %5 at 0:1
    %7 = slot_address 2
    store address %7, 0, %5
    store address %3, 0, %5
    store i64 %3, 8, %6
    %8, %9 = call 0 at 0:1
    %10 = slot_address 3
    store address %10, 0, %8
    store address %3, 16, %8
    store i64 %3, 24, %9
    check_null %5 at 0:1
    %11 = offset_address %5, 18446744073709551600
    %12 = load i64 %11, 8
    check_null %8 at 0:1
    %13 = offset_address %8, 18446744073709551600
    %14 = load i64 %13, 8
    %15 = add i64 %6, %9
    %16 = add i64 %12, %14
    %17 = constant i64 2
    %18 = call_runtime join_texts, %3, %17, %15, %16 at 0:1
    %19 = constant address 0
    %20 = not_equal address %18, %19
    check %20, no_memory_left at 0:1
    %21 = slot_address 4
    store address %21, 0, %18
    %22 = slot_address 4
    %23 = load address %22, 0
    call 4, %23 at 0:1
    %24 = slot_address 3
    %25 = load address %24, 0
    call 4, %25 at 0:1
    %26 = slot_address 2
    %27 = load address %26, 0
    call 4, %27 at 0:1
    %28 = slot_address 0
    %29 = load address %28, 0
    call 4, %29 at 0:1
    return
)");
}

TEST(text_join_emitter, compound_assignment) {
    expect_code("func test(ref string a, string b) { a += b; }", "test", R"(  block 0 (%0: address, %1: i64, %2: address, %3: i64):
    %4 = slot_address 0
    store address %4, 0, %0
    store i64 %4, 8, %1
    %5 = slot_address 1
    store address %5, 0, %2
    store i64 %5, 8, %3
    %6 = slot_address 0
    %7 = load address %6, 0
    check_null %7 at 0:1
    %8 = slot_address 2
    %9 = load address %7, 0
    %10 = load i64 %7, 8
    store address %8, 0, %9
    store i64 %8, 8, %10
    %11 = slot_address 1
    %12 = load address %11, 0
    %13 = load i64 %11, 8
    store address %8, 16, %12
    store i64 %8, 24, %13
    check_null %9 at 0:1
    %14 = offset_address %9, 18446744073709551600
    %15 = load i64 %14, 8
    check_null %12 at 0:1
    %16 = offset_address %12, 18446744073709551600
    %17 = load i64 %16, 8
    %18 = add i64 %10, %13
    %19 = add i64 %15, %17
    %20 = constant i64 2
    %21 = call_runtime join_texts, %8, %20, %18, %19 at 0:1
    %22 = constant address 0
    %23 = not_equal address %21, %22
    check %23, no_memory_left at 0:1
    %24 = load address %7, 0
    call 2, %24 at 0:1
    store address %7, 0, %21
    store i64 %7, 8, %18
    %25 = slot_address 1
    %26 = load address %25, 0
    call 2, %26 at 0:1
    return
)");
}

TEST(text_join_emitter, compound_assignment_with_a_call) {
    expect_code("func f() -> string { return null; } func test(string a) { a += f(); }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = slot_address 1
    %5 = load address %3, 0
    %6 = load i64 %3, 8
    call 3, %5 at 0:1
    %7 = slot_address 2
    store address %7, 0, %5
    store address %4, 0, %5
    store i64 %4, 8, %6
    %8, %9 = call 0 at 0:1
    %10 = slot_address 3
    store address %10, 0, %8
    store address %4, 16, %8
    store i64 %4, 24, %9
    check_null %5 at 0:1
    %11 = offset_address %5, 18446744073709551600
    %12 = load i64 %11, 8
    check_null %8 at 0:1
    %13 = offset_address %8, 18446744073709551600
    %14 = load i64 %13, 8
    %15 = add i64 %6, %9
    %16 = add i64 %12, %14
    %17 = constant i64 2
    %18 = call_runtime join_texts, %4, %17, %15, %16 at 0:1
    %19 = constant address 0
    %20 = not_equal address %18, %19
    check %20, no_memory_left at 0:1
    %21 = load address %3, 0
    call 4, %21 at 0:1
    store address %3, 0, %18
    store i64 %3, 8, %15
    %22 = slot_address 3
    %23 = load address %22, 0
    call 4, %23 at 0:1
    %24 = slot_address 2
    %25 = load address %24, 0
    call 4, %25 at 0:1
    %26 = slot_address 0
    %27 = load address %26, 0
    call 4, %27 at 0:1
    return
)");
}

TEST(text_join_emitter, null_constant) {
    expect_code("func test() -> string { const string a = null; return \"x\" + a; }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = constant address 0
    %2 = constant i64 0
    store address %0, 0, %1
    store i64 %0, 8, %2
    %3 = slot_address 1
    %4 = data_address 0
    store address %3, 0, %4
    %5 = constant i64 1
    store i64 %3, 8, %5
    %6 = constant address 0
    %7 = constant i64 0
    store address %3, 16, %6
    store i64 %3, 24, %7
    check_null %6 at 0:1
    %8 = offset_address %6, 18446744073709551600
    %9 = load i64 %8, 8
    %10 = constant i64 1
    %11 = add i64 %7, %10
    %12 = constant i64 1
    %13 = add i64 %9, %12
    %14 = constant i64 2
    %15 = call_runtime join_texts, %3, %14, %11, %13 at 0:1
    %16 = constant address 0
    %17 = not_equal address %15, %16
    check %17, no_memory_left at 0:1
    return %15, %11
)");
}

//a text of the compiler never becomes longer than the limit for constants, so these stay two parts
TEST(text_join_emitter, long_constants) {
    const std::string text(shade::limits::maximum_constant_text_length / 2 + 1, 'x');
    const emitted_source source(std::format("func test() -> string {{ return string(5) + \"{}\" + \"{}\"; }}", text, text));

    for (const auto &constant : source.program.constant_data) {
        EXPECT_LE(constant.size(), shade::limits::maximum_constant_text_length);
    }

    EXPECT_NE(source.describe_code("test").find("call_runtime join_texts"), std::string::npos);
}
