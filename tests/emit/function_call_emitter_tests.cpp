//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <gtest/gtest.h>

#include "emitted_source.hpp"

TEST(function_call_emitter, arguments_from_left_to_right) {
    expect_code(R"(func f(i32 a, i64 b) -> i32 { return a; }
func test() -> i32 {
    return f(1, 2);
})", "test", R"(  block 0:
    %0 = constant i32 1
    %1 = constant i64 2
    %2 = call 0, %0, %1 at 0:3
    return %2
)");
}

TEST(function_call_emitter, function_without_a_result) {
    expect_code(R"(func f() { }
func test() { f(); })", "test", R"(  block 0:
    call 0 at 0:2
    return
)");
}

TEST(function_call_emitter, default_values_are_emitted_at_the_call) {
    expect_code(R"(func f(i32 a, i64 b = 5, f32 c = 2) { }
func test() { f(1); })", "test", R"(  block 0:
    %0 = constant i32 1
    %1 = constant i64 5
    %2 = constant f32 2
    call 0, %0, %1, %2 at 0:2
    return
)");
}

TEST(function_call_emitter, a_function_can_call_itself_and_a_later_one) {
    expect_code(R"(func test() { test(); f(); }
func f() { })", "test", R"(  block 0:
    call 0 at 0:1
    call 1 at 0:1
    return
)");
}

TEST(function_call_emitter, a_call_in_an_argument_keeps_its_own_line) {
    expect_code(R"(func f(i32 a) -> i32 { return a; }
func test() -> i32 {
    return f(
        f(1));
})", "test", R"(  block 0:
    %0 = constant i32 1
    %1 = call 0, %0 at 0:4
    %2 = call 0, %1 at 0:3
    return %2
)");
}
