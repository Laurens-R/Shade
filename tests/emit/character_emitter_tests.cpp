//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <gtest/gtest.h>

#include "emitted_source.hpp"

//see /docs/compiler/code-generation/strings.md#indexes-lengthof-and-conversions
TEST(character_emitter, length) {
    expect_code("func test(const ref string s) -> u64 {\nreturn lengthof(s);\n}", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    check_null %4 at 0:2
    %5 = load address %4, 0
    %6 = load i64 %4, 8
    check_null %5 at 0:2
    %7 = offset_address %5, 18446744073709551600
    %8 = load i64 %7, 8
    return %8
)");
}

TEST(character_emitter, byte_length) {
    expect_code("func test(const ref string s) -> u64 {\nreturn byte_length(s);\n}", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    check_null %4 at 0:2
    %5 = load address %4, 0
    %6 = load i64 %4, 8
    check_null %5 at 0:2
    return %6
)");
}

TEST(character_emitter, constant_text) {
    expect_code("func test() -> u64 {\nreturn lengthof(\"hé\");\n}", "test", R"(  block 0:
    %0 = data_address 0
    %1 = constant i64 3
    check_null %0 at 0:2
    %2 = offset_address %0, 18446744073709551600
    %3 = load i64 %2, 8
    return %3
)");
}

TEST(character_emitter, index) {
    expect_code("func test(const ref string s, u8 i) -> char {\nreturn s[i];\n}", "test", R"(  block 0 (%0: address, %1: i64, %2: i8):
    %3 = slot_address 0
    store address %3, 0, %0
    store i64 %3, 8, %1
    %4 = slot_address 1
    store i8 %4, 0, %2
    %5 = slot_address 0
    %6 = load address %5, 0
    check_null %6 at 0:2
    %7 = load address %6, 0
    %8 = load i64 %6, 8
    check_null %7 at 0:2
    %9 = slot_address 1
    %10 = load i8 %9, 0
    %11 = extend_unsigned i64 %10
    %12 = offset_address %7, 18446744073709551600
    %13 = load i64 %12, 8
    check_bounds %11, %13 at 0:2
    %14 = equal i64 %13, %8
    branch %14, block 1, block 2

  block 1:
    %16 = element_address %7, %11, 1
    %17 = load i8 %16, 0
    %18 = extend_unsigned i32 %17
    jump block 3(%18)

  block 2:
    %19 = call_runtime get_character, %7, %8, %11 at 0:2
    jump block 3(%19)

  block 3 (%15: i32):
    return %15
)");
}

//the call can replace the text of `s`, so it is counted until the end of the statement
TEST(character_emitter, index_with_a_call) {
    expect_code("func f() -> i64 { return 0; } func test(const ref string s) -> char {\nreturn s[f()];\n}", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    check_null %4 at 0:2
    %5 = load address %4, 0
    %6 = load i64 %4, 8
    call 3, %5 at 0:2
    %7 = slot_address 1
    store address %7, 0, %5
    check_null %5 at 0:2
    %8 = call 0 at 0:2
    %9 = offset_address %5, 18446744073709551600
    %10 = load i64 %9, 8
    check_bounds %8, %10 at 0:2
    %11 = equal i64 %10, %6
    branch %11, block 1, block 2

  block 1:
    %13 = element_address %5, %8, 1
    %14 = load i8 %13, 0
    %15 = extend_unsigned i32 %14
    jump block 3(%15)

  block 2:
    %16 = call_runtime get_character, %5, %6, %8 at 0:2
    jump block 3(%16)

  block 3 (%12: i32):
    %17 = slot_address 1
    %18 = load address %17, 0
    call 4, %18 at 0:2
    return %12
)");
}
