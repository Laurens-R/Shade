//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <gtest/gtest.h>

#include "emitted_source.hpp"

//see /docs/compiler/code-generation/strings.md#indexes-lengthof-and-conversions
TEST(loose_text_emitter, signed_integer) {
    expect_code("func test(i8 a) -> string { return a; }", "test", R"(  block 0 (%0: i8):
    %1 = slot_address 0
    store i8 %1, 0, %0
    %2 = slot_address 0
    %3 = load i8 %2, 0
    %4 = extend_signed i64 %3
    %5 = slot_address 1
    %6 = call_runtime write_integer, %5, %4 at 0:1
    %7 = call_runtime create_text, %5, %6, %6 at 0:1
    %8 = constant address 0
    %9 = not_equal address %7, %8
    check %9, no_memory_left at 0:1
    return %7, %6
)");
}

TEST(loose_text_emitter, unsigned_integer) {
    expect_code("func test(u32 a) -> string { return string(a); }", "test", R"(  block 0 (%0: i32):
    %1 = slot_address 0
    store i32 %1, 0, %0
    %2 = slot_address 0
    %3 = load i32 %2, 0
    %4 = extend_unsigned i64 %3
    %5 = slot_address 1
    %6 = call_runtime write_unsigned, %5, %4 at 0:1
    %7 = call_runtime create_text, %5, %6, %6 at 0:1
    %8 = constant address 0
    %9 = not_equal address %7, %8
    check %9, no_memory_left at 0:1
    return %7, %6
)");
}

TEST(loose_text_emitter, floating_point_number) {
    expect_code("func test(f32 a) -> string { return a; }", "test", R"(  block 0 (%0: f32):
    %1 = slot_address 0
    store f32 %1, 0, %0
    %2 = slot_address 0
    %3 = load f32 %2, 0
    %4 = slot_address 1
    %5 = call_runtime write_f32, %4, %3 at 0:1
    %6 = call_runtime create_text, %4, %5, %5 at 0:1
    %7 = constant address 0
    %8 = not_equal address %6, %7
    check %8, no_memory_left at 0:1
    return %6, %5
)");
}

TEST(loose_text_emitter, character) {
    expect_code("func test(char a) -> string { return a; }", "test", R"(  block 0 (%0: i32):
    %1 = slot_address 0
    store i32 %1, 0, %0
    %2 = slot_address 0
    %3 = load i32 %2, 0
    %4 = slot_address 1
    %5 = call_runtime write_character, %4, %3 at 0:1
    %6 = constant i64 1
    %7 = call_runtime create_text, %4, %5, %6 at 0:1
    %8 = constant address 0
    %9 = not_equal address %7, %8
    check %9, no_memory_left at 0:1
    return %7, %5
)");
}

TEST(loose_text_emitter, boolean) {
    expect_code("func test(bool a) -> string { return a; }", "test", R"(  block 0 (%0: bool):
    %1 = slot_address 0
    store bool %1, 0, %0
    %2 = slot_address 0
    %3 = load bool %2, 0
    %6 = data_address 0
    %7 = constant i64 4
    %8 = data_address 1
    %9 = constant i64 5
    branch %3, block 1(%6, %7), block 1(%8, %9)

  block 1 (%4: address, %5: i64):
    return %4, %5
)");
}

TEST(loose_text_emitter, replaced_text) {
    expect_code("func test(ref string a, f64 b) { a = b; }", "test", R"(  block 0 (%0: address, %1: i64, %2: f64):
    %3 = slot_address 0
    store address %3, 0, %0
    store i64 %3, 8, %1
    %4 = slot_address 1
    store f64 %4, 0, %2
    %5 = slot_address 0
    %6 = load address %5, 0
    check_null %6 at 0:1
    %7 = slot_address 1
    %8 = load f64 %7, 0
    %9 = slot_address 2
    %10 = call_runtime write_f64, %9, %8 at 0:1
    %11 = call_runtime create_text, %9, %10, %10 at 0:1
    %12 = constant address 0
    %13 = not_equal address %11, %12
    check %13, no_memory_left at 0:1
    %14 = load address %6, 0
    call 2, %14 at 0:1
    store address %6, 0, %11
    store i64 %6, 8, %10
    return
)");
}

TEST(loose_text_emitter, moved_number) {
    expect_code("func test(i64 a) { string b <- a; }", "test", R"(  block 0 (%0: i64):
    %1 = slot_address 0
    store i64 %1, 0, %0
    %2 = slot_address 1
    %3 = slot_address 0
    %4 = load i64 %3, 0
    %5 = slot_address 2
    %6 = call_runtime write_integer, %5, %4 at 0:1
    %7 = call_runtime create_text, %5, %6, %6 at 0:1
    %8 = constant address 0
    %9 = not_equal address %7, %8
    check %9, no_memory_left at 0:1
    store address %2, 0, %7
    store i64 %2, 8, %6
    %10 = slot_address 1
    %11 = load address %10, 0
    call 2, %11 at 0:1
    return
)");
}

TEST(loose_text_emitter, reference_to_a_new_text) {
    expect_code("func test(i64 a) { const ref string b := a; }", "test", R"(  block 0 (%0: i64):
    %1 = slot_address 0
    store i64 %1, 0, %0
    %2 = slot_address 1
    %3 = slot_address 2
    %4 = slot_address 0
    %5 = load i64 %4, 0
    %6 = slot_address 3
    %7 = call_runtime write_integer, %6, %5 at 0:1
    %8 = call_runtime create_text, %6, %7, %7 at 0:1
    %9 = constant address 0
    %10 = not_equal address %8, %9
    check %10, no_memory_left at 0:1
    store address %3, 0, %8
    store i64 %3, 8, %7
    %11 = constant i64 16
    store address %2, 0, %3
    store i64 %2, 8, %11
    %12 = slot_address 2
    %13 = load address %12, 0
    call 2, %13 at 0:1
    return
)");
}
