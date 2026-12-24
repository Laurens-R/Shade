//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <gtest/gtest.h>

#include "emitted_source.hpp"

TEST(array_copy_emitter, two_dynamic_arrays) {
    //the lengths are compared at the line of the operator
    expect_code("func test(i32[] a, i32[] b) {\na =\nb; }", "test", R"(  block 0 (%0: address, %1: i64, %2: address, %3: i64):
    %4 = slot_address 0
    store address %4, 0, %0
    store i64 %4, 8, %1
    %5 = slot_address 1
    store address %5, 0, %2
    store i64 %5, 8, %3
    %6 = slot_address 0
    %7 = load address %6, 0
    %8 = load i64 %6, 8
    check_null %7 at 0:2
    %9 = slot_address 1
    %10 = load address %9, 0
    %11 = load i64 %9, 8
    check_null %10 at 0:3
    %12 = equal i64 %8, %11
    check %12, different_number_of_elements at 0:2
    %13 = constant i64 4
    %14 = multiply i64 %8, %13
    copy_memory %7, %10, %14
    return
)");
}

TEST(array_copy_emitter, list) {
    expect_code("func test(i32[] a, i32 n) { a = { n, 5 }; }", "test", R"(  block 0 (%0: address, %1: i64, %2: i32):
    %3 = slot_address 0
    store address %3, 0, %0
    store i64 %3, 8, %1
    %4 = slot_address 1
    store i32 %4, 0, %2
    %5 = slot_address 0
    %6 = load address %5, 0
    %7 = load i64 %5, 8
    check_null %6 at 0:1
    %8 = slot_address 2
    %9 = offset_address %8, 0
    %10 = slot_address 1
    %11 = load i32 %10, 0
    store i32 %9, 0, %11
    %12 = offset_address %8, 4
    %13 = constant i32 5
    store i32 %12, 0, %13
    %14 = constant i64 2
    %15 = equal i64 %7, %14
    check %15, different_number_of_elements at 0:1
    %16 = constant i64 4
    %17 = multiply i64 %7, %16
    copy_memory %6, %8, %17
    return
)");
}

TEST(array_copy_emitter, first_value_of_a_fixed_array) {
    expect_code("func test(i32[] a) { i32[2] b = a; }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 1
    %4 = slot_address 0
    %5 = load address %4, 0
    %6 = load i64 %4, 8
    check_null %5 at 0:1
    %7 = constant i64 2
    %8 = equal i64 %7, %6
    check %8, different_number_of_elements at 0:1
    %9 = constant i64 4
    %10 = multiply i64 %7, %9
    copy_memory %3, %5, %10
    return
)");
}

TEST(array_copy_emitter, new_elements_with_an_owner) {
    //without a destructor, the old elements are released, and the new ones move out of their own array
    expect_code("struct box { owned i32[] items; }\nfunc make() -> owned box[] { return null; }\nfunc test(box[] a) { a = make(); }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = load i64 %3, 8
    check_null %4 at 0:3
    %6, %7 = call 0 at 0:3
    check_null %6 at 0:3
    %8 = equal i64 %5, %7
    check %8, different_number_of_elements at 0:3
    %9 = function_address 3
    %10 = constant i64 1
    %11 = multiply i64 %5, %10
    call 4, %4, %9, %11 at 0:3
    %12 = constant i64 16
    %13 = multiply i64 %5, %12
    copy_memory %4, %6, %13
    call_runtime free_block, %6 at 0:3
    return
)");
}

TEST(array_copy_emitter, new_elements_with_a_destructor) {
    //the elements are exchanged, and the old ones are released together with the new array
    expect_code("struct file { i32 id; destructor() { } }\nfunc make() -> owned file[] { return null; }\nfunc test(file[] a) { a = make(); }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = load i64 %3, 8
    check_null %4 at 0:3
    %6, %7 = call 1 at 0:3
    check_null %6 at 0:3
    %8 = equal i64 %5, %7
    check %8, different_number_of_elements at 0:3
    %9 = slot_address 1
    %10 = slot_address 2
    %11 = constant i64 0
    store i64 %10, 0, %11
    jump block 1

  block 1:
    %12 = load i64 %10, 0
    %13 = less_unsigned i64 %12, %5
    branch %13, block 2, block 4

  block 2:
    %14 = element_address %4, %12, 4
    %15 = element_address %6, %12, 4
    %16 = constant i64 4
    copy_memory %9, %14, %16
    %17 = constant i64 4
    copy_memory %14, %15, %17
    %18 = constant i64 4
    copy_memory %15, %9, %18
    jump block 3

  block 3:
    %19 = constant i64 1
    %20 = add i64 %12, %19
    store i64 %10, 0, %20
    jump block 1

  block 4:
    %21 = function_address 4
    %22 = constant i64 1
    %23 = multiply i64 %7, %22
    call 5, %6, %21, %23 at 0:3
    return
)");
}
