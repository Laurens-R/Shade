//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <gtest/gtest.h>

#include "emitted_source.hpp"

//see /docs/compiler/code-generation/strings.md#comparing
TEST(text_comparison_emitter, equal) {
    expect_code("func test(string a, string b) -> bool { return a == b; }", "test", R"(  block 0 (%0: address, %1: i64, %2: address, %3: i64):
    %4 = slot_address 0
    store address %4, 0, %0
    store i64 %4, 8, %1
    %5 = slot_address 1
    store address %5, 0, %2
    store i64 %5, 8, %3
    %6 = slot_address 0
    %7 = load address %6, 0
    %8 = load i64 %6, 8
    %9 = slot_address 1
    %10 = load address %9, 0
    %11 = load i64 %9, 8
    %12 = call_runtime equal_texts, %7, %8, %10, %11 at 0:1
    %13 = slot_address 1
    %14 = load address %13, 0
    call 2, %14 at 0:1
    %15 = slot_address 0
    %16 = load address %15, 0
    call 2, %16 at 0:1
    return %12
)");
}

TEST(text_comparison_emitter, not_equal_to_a_literal) {
    expect_code("func test(string a) -> bool { return a != \"é\"; }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = load i64 %3, 8
    %6 = data_address 0
    %7 = constant i64 2
    %8 = call_runtime equal_texts, %4, %5, %6, %7 at 0:1
    %9 = logical_not %8
    %10 = slot_address 0
    %11 = load address %10, 0
    call 2, %11 at 0:1
    return %9
)");
}

TEST(text_comparison_emitter, order) {
    expect_code("func test(string a, string b) -> bool { return a <= b; }", "test", R"(  block 0 (%0: address, %1: i64, %2: address, %3: i64):
    %4 = slot_address 0
    store address %4, 0, %0
    store i64 %4, 8, %1
    %5 = slot_address 1
    store address %5, 0, %2
    store i64 %5, 8, %3
    %6 = slot_address 0
    %7 = load address %6, 0
    %8 = load i64 %6, 8
    %9 = slot_address 1
    %10 = load address %9, 0
    %11 = load i64 %9, 8
    check_null %7 at 0:1
    check_null %10 at 0:1
    %12 = call_runtime compare_texts, %7, %8, %10, %11 at 0:1
    %13 = constant i32 0
    %14 = less_equal_signed i32 %12, %13
    %15 = slot_address 1
    %16 = load address %15, 0
    call 2, %16 at 0:1
    %17 = slot_address 0
    %18 = load address %17, 0
    call 2, %18 at 0:1
    return %14
)");
}

TEST(text_comparison_emitter, order_with_a_loose_text) {
    expect_code("func test(i64 a) -> bool { return string(a) > \"1\"; }", "test", R"(  block 0 (%0: i64):
    %1 = slot_address 0
    store i64 %1, 0, %0
    %2 = slot_address 0
    %3 = load i64 %2, 0
    %4 = slot_address 1
    %5 = call_runtime write_integer, %4, %3 at 0:1
    %6 = data_address 0
    %7 = constant i64 1
    %8 = call_runtime compare_texts, %4, %5, %6, %7 at 0:1
    %9 = constant i32 0
    %10 = less_signed i32 %9, %8
    return %10
)");
}

TEST(text_comparison_emitter, new_text) {
    expect_code("func test(string a) -> bool { return a + \"b\" == a; }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 1
    %4 = data_address 0
    store address %3, 16, %4
    %5 = constant i64 1
    store i64 %3, 24, %5
    %6 = slot_address 0
    %7 = load address %6, 0
    %8 = load i64 %6, 8
    store address %3, 0, %7
    store i64 %3, 8, %8
    check_null %7 at 0:1
    %9 = offset_address %7, 18446744073709551600
    %10 = load i64 %9, 8
    %11 = constant i64 1
    %12 = add i64 %8, %11
    %13 = constant i64 1
    %14 = add i64 %10, %13
    %15 = constant i64 2
    %16 = call_runtime join_texts, %3, %15, %12, %14 at 0:1
    %17 = constant address 0
    %18 = not_equal address %16, %17
    check %18, no_memory_left at 0:1
    %19 = slot_address 2
    store address %19, 0, %16
    %20 = slot_address 0
    %21 = load address %20, 0
    %22 = load i64 %20, 8
    %23 = call_runtime equal_texts, %16, %12, %21, %22 at 0:1
    %24 = slot_address 2
    %25 = load address %24, 0
    call 2, %25 at 0:1
    %26 = slot_address 0
    %27 = load address %26, 0
    call 2, %27 at 0:1
    return %23
)");
}
