//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <gtest/gtest.h>

#include "emitted_source.hpp"

//see /docs/compiler/code-generation/strings.md#characters-of-a-string
TEST(character_loop_emitter, characters) {
    expect_code("func test(string a) { foreach (char b in a) { } }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = load i64 %3, 8
    call 2, %4 at 0:1
    %6 = slot_address 2
    store address %6, 0, %4
    check_null %4 at 0:1
    %7 = slot_address 3
    %8 = constant i64 0
    store i64 %7, 0, %8
    jump block 1

  block 1:
    %11 = load i64 %7, 0
    %12 = not_equal i64 %11, %5
    branch %12, block 2, block 6

  block 2:
    %13 = element_address %4, %11, 1
    %14 = load i8 %13, 0
    %15 = constant i8 -128
    %16 = less_unsigned i8 %14, %15
    branch %16, block 3, block 4

  block 3:
    %17 = extend_unsigned i32 %14
    %18 = constant i64 1
    jump block 5(%17, %18)

  block 4:
    %19 = subtract i64 %5, %11
    %20 = call_runtime read_character, %13, %19 at 0:1
    %21 = constant i64 32
    %22 = shift_right_unsigned i64 %20, %21
    %23 = truncate i32 %20
    jump block 5(%23, %22)

  block 5 (%9: i32, %10: i64):
    %24 = add i64 %11, %10
    store i64 %7, 0, %24
    %25 = slot_address 1
    store i32 %25, 0, %9
    jump block 1

  block 6:
    %26 = slot_address 2
    %27 = load address %26, 0
    call 3, %27 at 0:1
    %28 = slot_address 0
    %29 = load address %28, 0
    call 3, %29 at 0:1
    return
)");
}

TEST(character_loop_emitter, strings) {
    expect_code("func test(string a) { foreach (string b in a) { } }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = load i64 %3, 8
    call 2, %4 at 0:1
    %6 = slot_address 2
    store address %6, 0, %4
    check_null %4 at 0:1
    %7 = slot_address 3
    %8 = constant i64 0
    store i64 %7, 0, %8
    jump block 1

  block 1:
    %11 = load i64 %7, 0
    %12 = not_equal i64 %11, %5
    branch %12, block 2, block 6

  block 2:
    %13 = element_address %4, %11, 1
    %14 = load i8 %13, 0
    %15 = constant i8 -128
    %16 = less_unsigned i8 %14, %15
    branch %16, block 3, block 4

  block 3:
    %17 = extend_unsigned i32 %14
    %18 = constant i64 1
    jump block 5(%17, %18)

  block 4:
    %19 = subtract i64 %5, %11
    %20 = call_runtime read_character, %13, %19 at 0:1
    %21 = constant i64 32
    %22 = shift_right_unsigned i64 %20, %21
    %23 = truncate i32 %20
    jump block 5(%23, %22)

  block 5 (%9: i32, %10: i64):
    %24 = add i64 %11, %10
    store i64 %7, 0, %24
    %25 = slot_address 4
    %26 = call_runtime write_character, %25, %9 at 0:1
    %27 = constant i64 1
    %28 = slot_address 1
    %29 = call_runtime create_text, %25, %26, %27 at 0:1
    %30 = constant address 0
    %31 = not_equal address %29, %30
    check %31, no_memory_left at 0:1
    store address %28, 0, %29
    store i64 %28, 8, %26
    %32 = slot_address 1
    %33 = load address %32, 0
    call 3, %33 at 0:1
    jump block 1

  block 6:
    %34 = slot_address 2
    %35 = load address %34, 0
    call 3, %35 at 0:1
    %36 = slot_address 0
    %37 = load address %36, 0
    call 3, %37 at 0:1
    return
)");
}
