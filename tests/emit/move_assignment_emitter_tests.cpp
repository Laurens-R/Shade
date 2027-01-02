//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <gtest/gtest.h>

#include "emitted_source.hpp"

TEST(move_assignment_emitter, number) {
    expect_code("func test(i32 a, i32 b) { a <- b; }", "test", R"(  block 0 (%0: i32, %1: i32):
    %2 = slot_address 0
    store i32 %2, 0, %0
    %3 = slot_address 1
    store i32 %3, 0, %1
    %4 = slot_address 0
    %5 = slot_address 1
    %6 = load i32 %5, 0
    store i32 %4, 0, %6
    return
)");
}

TEST(move_assignment_emitter, reference) {
    expect_code("struct s { ref i32 r; }\nfunc test(ref s a, ref i32 b) { a.r <- b; }", "test", R"(  block 0 (%0: address, %1: i64, %2: address, %3: i64):
    %4 = slot_address 0
    store address %4, 0, %0
    store i64 %4, 8, %1
    %5 = slot_address 1
    store address %5, 0, %2
    store i64 %5, 8, %3
    %6 = slot_address 0
    %7 = load address %6, 0
    check_null %7 at 0:2
    %8 = offset_address %7, 0
    %9 = slot_address 1
    %10 = load address %9, 0
    %11 = constant i64 4
    store address %8, 0, %10
    store i64 %8, 8, %11
    return
)");
}

TEST(move_assignment_emitter, struct_without_a_release) {
    //both indexes are checked before anything changes, and an element that is moved to itself keeps its value
    expect_code("struct s { i32 x; }\nfunc test(s[2] a) { a[0] <- a[1]; }", "test", R"(  block 0 (%0: address):
    %1 = constant i64 0
    %2 = constant i64 2
    check_bounds %1, %2 at 0:2
    %3 = element_address %0, %1, 4
    %4 = constant i64 1
    %5 = constant i64 2
    check_bounds %4, %5 at 0:2
    %6 = element_address %0, %4, 4
    %7 = not_equal address %3, %6
    branch %7, block 1, block 2

  block 1:
    %8 = constant i64 4
    copy_memory %3, %6, %8
    %9 = constant i64 4
    clear_memory %6, %9
    jump block 2

  block 2:
    return
)");
}

TEST(move_assignment_emitter, struct_in_a_local_variable) {
    //nothing is left behind, and a copy to the same place changes nothing
    expect_code("struct s { i32 x; i64 y; }\nfunc test(s a, s b) { a <- b; }", "test", R"(  block 0 (%0: address, %1: address):
    %2 = constant i64 16
    copy_memory %0, %1, %2
    return
)");
}
