//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <gtest/gtest.h>

#include "emitted_source.hpp"

//see /docs/compiler/code-generation/strings.md#a-part-of-a-string
TEST(substring_emitter, part) {
    expect_code("func test(string a, i64 b, u8 c) -> string { return substring(a, b, c); }", "test", R"(  block 0 (%0: address, %1: i64, %2: i64, %3: i8):
    %4 = slot_address 0
    store address %4, 0, %0
    store i64 %4, 8, %1
    %5 = slot_address 1
    store i64 %5, 0, %2
    %6 = slot_address 2
    store i8 %6, 0, %3
    %7 = slot_address 0
    %8 = load address %7, 0
    %9 = load i64 %7, 8
    check_null %8 at 0:1
    %10 = slot_address 1
    %11 = load i64 %10, 0
    %12 = slot_address 2
    %13 = load i8 %12, 0
    %14 = extend_unsigned i64 %13
    %15 = offset_address %8, 18446744073709551600
    %16 = load i64 %15, 8
    %17 = less_equal_unsigned i64 %11, %16
    check %17, text_part_out_of_bounds at 0:1
    %18 = subtract i64 %16, %11
    %19 = less_equal_unsigned i64 %14, %18
    check %19, text_part_out_of_bounds at 0:1
    %20 = equal i64 %16, %9
    branch %20, block 1, block 2

  block 1:
    %23 = element_address %8, %11, 1
    jump block 3(%23, %14)

  block 2:
    %24 = call_runtime get_character_bytes, %8, %9, %11 at 0:1
    %25 = element_address %8, %24, 1
    %26 = subtract i64 %9, %24
    %27 = call_runtime get_character_bytes, %25, %26, %14 at 0:1
    jump block 3(%25, %27)

  block 3 (%21: address, %22: i64):
    %28 = call_runtime create_text, %21, %22, %14 at 0:1
    %29 = constant address 0
    %30 = not_equal address %28, %29
    check %30, no_memory_left at 0:1
    %31 = slot_address 0
    %32 = load address %31, 0
    call 2, %32 at 0:1
    return %28, %22
)");
}

TEST(substring_emitter, text_that_can_be_replaced) {
    expect_code("func f() -> i64 { return 0; } func test(string a) { substring(a, 0, f()); }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = load i64 %3, 8
    call 3, %4 at 0:1
    %6 = slot_address 1
    store address %6, 0, %4
    check_null %4 at 0:1
    %7 = constant i64 0
    %8 = call 0 at 0:1
    %9 = offset_address %4, 18446744073709551600
    %10 = load i64 %9, 8
    %11 = less_equal_unsigned i64 %7, %10
    check %11, text_part_out_of_bounds at 0:1
    %12 = subtract i64 %10, %7
    %13 = less_equal_unsigned i64 %8, %12
    check %13, text_part_out_of_bounds at 0:1
    %14 = equal i64 %10, %5
    branch %14, block 1, block 2

  block 1:
    %17 = element_address %4, %7, 1
    jump block 3(%17, %8)

  block 2:
    %18 = call_runtime get_character_bytes, %4, %5, %7 at 0:1
    %19 = element_address %4, %18, 1
    %20 = subtract i64 %5, %18
    %21 = call_runtime get_character_bytes, %19, %20, %8 at 0:1
    jump block 3(%19, %21)

  block 3 (%15: address, %16: i64):
    %22 = call_runtime create_text, %15, %16, %8 at 0:1
    %23 = constant address 0
    %24 = not_equal address %22, %23
    check %24, no_memory_left at 0:1
    %25 = slot_address 2
    store address %25, 0, %22
    %26 = slot_address 2
    %27 = load address %26, 0
    call 4, %27 at 0:1
    %28 = slot_address 1
    %29 = load address %28, 0
    call 4, %29 at 0:1
    %30 = slot_address 0
    %31 = load address %30, 0
    call 4, %31 at 0:1
    return
)");
}
