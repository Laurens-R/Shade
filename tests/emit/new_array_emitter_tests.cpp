//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <gtest/gtest.h>

#include "emitted_source.hpp"

TEST(new_array_emitter, array_with_a_size) {
    //the line of the allocation is that of the type, and that of the release is the declaration
    expect_code("func test(i32 n) {\nowned i32[] a :=\ni32[n]; }", "test", R"(  block 0 (%0: i32):
    %1 = slot_address 0
    store i32 %1, 0, %0
    %2 = slot_address 1
    %3 = slot_address 0
    %4 = load i32 %3, 0
    %5 = extend_signed i64 %4
    %6 = constant i64 0
    %7 = less_equal_signed i64 %6, %5
    check %7, negative_size at 0:3
    %8 = constant i64 4
    %9 = call_runtime allocate_array, %5, %8 at 0:3
    %10 = constant address 0
    %11 = not_equal address %9, %10
    check %11, no_memory_left at 0:3
    %12 = constant i64 4
    %13 = multiply i64 %5, %12
    clear_memory %9, %13
    store address %2, 0, %9
    store i64 %2, 8, %5
    %14 = slot_address 1
    %15 = load address %14, 0
    %16 = load i64 %14, 8
    call_runtime free_block, %15 at 0:2
    return
)");
}

TEST(new_array_emitter, size_without_a_sign_is_not_checked) {
    expect_code("func test(u32 n) { owned i32[] a := i32[n]; }", "test", R"(  block 0 (%0: i32):
    %1 = slot_address 0
    store i32 %1, 0, %0
    %2 = slot_address 1
    %3 = slot_address 0
    %4 = load i32 %3, 0
    %5 = extend_unsigned i64 %4
    %6 = constant i64 4
    %7 = call_runtime allocate_array, %5, %6 at 0:1
    %8 = constant address 0
    %9 = not_equal address %7, %8
    check %9, no_memory_left at 0:1
    %10 = constant i64 4
    %11 = multiply i64 %5, %10
    clear_memory %7, %11
    store address %2, 0, %7
    store i64 %2, 8, %5
    %12 = slot_address 1
    %13 = load address %12, 0
    %14 = load i64 %12, 8
    call_runtime free_block, %13 at 0:1
    return
)");
}

TEST(new_array_emitter, rows) {
    //both sizes are checked before the first array is made
    expect_code("func test(i32 n, i64 m) { owned i32[][] a := i32[n][m]; }", "test", R"(  block 0 (%0: i32, %1: i64):
    %2 = slot_address 0
    store i32 %2, 0, %0
    %3 = slot_address 1
    store i64 %3, 0, %1
    %4 = slot_address 2
    %5 = slot_address 0
    %6 = load i32 %5, 0
    %7 = extend_signed i64 %6
    %8 = constant i64 0
    %9 = less_equal_signed i64 %8, %7
    check %9, negative_size at 0:1
    %10 = slot_address 1
    %11 = load i64 %10, 0
    %12 = constant i64 0
    %13 = less_equal_signed i64 %12, %11
    check %13, negative_size at 0:1
    %14 = constant i64 16
    %15 = call_runtime allocate_array, %7, %14 at 0:1
    %16 = constant address 0
    %17 = not_equal address %15, %16
    check %17, no_memory_left at 0:1
    %18 = slot_address 3
    %19 = constant i64 0
    store i64 %18, 0, %19
    jump block 1

  block 1:
    %20 = load i64 %18, 0
    %21 = less_unsigned i64 %20, %7
    branch %21, block 2, block 4

  block 2:
    %22 = element_address %15, %20, 16
    %23 = constant i64 4
    %24 = call_runtime allocate_array, %11, %23 at 0:1
    %25 = constant address 0
    %26 = not_equal address %24, %25
    check %26, no_memory_left at 0:1
    %27 = constant i64 4
    %28 = multiply i64 %11, %27
    clear_memory %24, %28
    store address %22, 0, %24
    store i64 %22, 8, %11
    jump block 3

  block 3:
    %29 = constant i64 1
    %30 = add i64 %20, %29
    store i64 %18, 0, %30
    jump block 1

  block 4:
    store address %4, 0, %15
    store i64 %4, 8, %7
    %31 = slot_address 2
    %32 = load address %31, 0
    %33 = load i64 %31, 8
    %34 = function_address 2
    %35 = constant i64 1
    %36 = multiply i64 %33, %35
    call 3, %32, %34, %36 at 0:1
    return
)");
}

TEST(new_array_emitter, rows_that_are_null) {
    expect_code("func test(i64 n) { owned i32[][] a := i32[n][]; }", "test", R"(  block 0 (%0: i64):
    %1 = slot_address 0
    store i64 %1, 0, %0
    %2 = slot_address 1
    %3 = slot_address 0
    %4 = load i64 %3, 0
    %5 = constant i64 0
    %6 = less_equal_signed i64 %5, %4
    check %6, negative_size at 0:1
    %7 = constant i64 16
    %8 = call_runtime allocate_array, %4, %7 at 0:1
    %9 = constant address 0
    %10 = not_equal address %8, %9
    check %10, no_memory_left at 0:1
    %11 = constant i64 16
    %12 = multiply i64 %4, %11
    clear_memory %8, %12
    store address %2, 0, %8
    store i64 %2, 8, %4
    %13 = slot_address 1
    %14 = load address %13, 0
    %15 = load i64 %13, 8
    %16 = function_address 2
    %17 = constant i64 1
    %18 = multiply i64 %15, %17
    call 3, %14, %16, %18 at 0:1
    return
)");
}

TEST(new_array_emitter, elements_with_a_constructor) {
    expect_code("struct item { i32 x; constructor() { x = 1; } }\nfunc test(i64 n) { owned item[] a := item[n]; }", "test", R"(  block 0 (%0: i64):
    %1 = slot_address 0
    store i64 %1, 0, %0
    %2 = slot_address 1
    %3 = slot_address 0
    %4 = load i64 %3, 0
    %5 = constant i64 0
    %6 = less_equal_signed i64 %5, %4
    check %6, negative_size at 0:2
    %7 = constant i64 4
    %8 = call_runtime allocate_array, %4, %7 at 0:2
    %9 = constant address 0
    %10 = not_equal address %8, %9
    check %10, no_memory_left at 0:2
    %11 = slot_address 2
    %12 = constant i64 0
    store i64 %11, 0, %12
    jump block 1

  block 1:
    %13 = load i64 %11, 0
    %14 = less_unsigned i64 %13, %4
    branch %14, block 2, block 4

  block 2:
    %15 = element_address %8, %13, 4
    call 0, %15 at 0:2
    jump block 3

  block 3:
    %16 = constant i64 1
    %17 = add i64 %13, %16
    store i64 %11, 0, %17
    jump block 1

  block 4:
    store address %2, 0, %8
    store i64 %2, 8, %4
    %18 = slot_address 1
    %19 = load address %18, 0
    %20 = load i64 %18, 8
    call_runtime free_block, %19 at 0:2
    return
)");
}

TEST(new_array_emitter, list) {
    expect_code("func test(i32 n) { owned i32[] a := { n, 5 }; }", "test", R"(  block 0 (%0: i32):
    %1 = slot_address 0
    store i32 %1, 0, %0
    %2 = slot_address 1
    %3 = slot_address 2
    %4 = offset_address %3, 0
    %5 = slot_address 0
    %6 = load i32 %5, 0
    store i32 %4, 0, %6
    %7 = offset_address %3, 4
    %8 = constant i32 5
    store i32 %7, 0, %8
    %9 = constant i64 2
    %10 = constant i64 4
    %11 = call_runtime allocate_array, %9, %10 at 0:1
    %12 = constant address 0
    %13 = not_equal address %11, %12
    check %13, no_memory_left at 0:1
    %14 = constant i64 8
    copy_memory %11, %3, %14
    store address %2, 0, %11
    store i64 %2, 8, %9
    %15 = slot_address 1
    %16 = load address %15, 0
    %17 = load i64 %15, 8
    call_runtime free_block, %16 at 0:1
    return
)");
}

TEST(new_array_emitter, function_values_with_an_owner) {
    expect_code("func test() { (owned ref func())[2] a; }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i64 32
    clear_memory %0, %1
    %2 = slot_address 0
    %3 = function_address 2
    %4 = constant i64 2
    call 3, %2, %3, %4 at 0:1
    return
)");
}
