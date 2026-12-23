//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <gtest/gtest.h>

#include "emitted_source.hpp"

TEST(variable_emitter, parameter_is_stored_in_its_slot) {
    const emitted_source source("func test(i8 a, const f64 b) -> f64 { return b; }");

    EXPECT_EQ(source.describe("test"), R"(function 0 "test" (i8, f64) -> f64
  slot 0: size 1, alignment 1
  slot 1: size 8, alignment 8

  block 0 (%0: i8, %1: f64):
    %2 = slot_address 0
    store i8 %2, 0, %0
    %3 = slot_address 1
    store f64 %3, 0, %1
    %4 = slot_address 1
    %5 = load f64 %4, 0
    return %5
)");
}

TEST(variable_emitter, variable_of_a_module) {
    const emitted_source source(R"(i32 a = 1;
module m { i64 b = 2; }
func test() -> i64 { return m::b; })");

    EXPECT_EQ(source.describe_code("test"), R"(  block 0:
    %0 = variable_address 1
    %1 = load i64 %0, 0
    return %1
)");
    EXPECT_EQ(source.describe_code(), R"(  block 0:
    %0 = variable_address 0
    %1 = constant i32 1
    store i32 %0, 0, %1
    %2 = variable_address 1
    %3 = constant i64 2
    store i64 %2, 0, %3
    return
)");
}

TEST(variable_emitter, variable_in_a_block_of_a_module_level_statement) {
    const emitted_source source("i32 a = 1; { i32 b = a; }");

    ASSERT_EQ(source.program.module_variables.size(), 1);
    EXPECT_EQ(source.describe_code(), R"(  block 0:
    %0 = variable_address 0
    %1 = constant i32 1
    store i32 %0, 0, %1
    %2 = slot_address 0
    %3 = variable_address 0
    %4 = load i32 %3, 0
    store i32 %2, 0, %4
    return
)");
}

TEST(variable_emitter, variables_with_the_same_name_have_their_own_slot) {
    expect_code("func test() { { i32 a = 1; } { i32 a = 2; a; } }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i32 1
    store i32 %0, 0, %1
    %2 = slot_address 1
    %3 = constant i32 2
    store i32 %2, 0, %3
    %4 = slot_address 1
    %5 = load i32 %4, 0
    return
)");
}

TEST(variable_emitter, constant_becomes_its_value) {
    expect_code("const i32 a = 5; const i64 b = a + 1; func test() -> i64 { return b; }", "test", R"(  block 0:
    %0 = constant i32 5
    %1 = constant i32 1
    %2 = add i32 %0, %1
    %3 = extend_signed i64 %2
    return %3
)");
}

TEST(variable_emitter, literal_of_a_constant_takes_its_type) {
    expect_code("func test() -> i64 { const i64 a = 5; return a; }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i64 5
    store i64 %0, 0, %1
    %2 = constant i64 5
    return %2
)");
}
