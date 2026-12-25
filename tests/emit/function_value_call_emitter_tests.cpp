//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <cstddef>

#include <gtest/gtest.h>

#include "emitted_source.hpp"

//see /docs/compiler/code-generation/functions-as-values.md
TEST(function_value_call_emitter, value_check_arguments_and_call) {
    expect_code("func next() -> i32 { return 1; }\nfunc test(ref func(i32, i64) -> i32 f) -> i32 {\nreturn f(next(), 2); }", "test", R"(  block 0 (%0: address, %1: address):
    %2 = slot_address 0
    store address %2, 0, %0
    store address %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = load address %3, 8
    check_null %4 at 0:3
    %6 = call 0 at 0:3
    %7 = constant i64 2
    %8 = call_address 0, %4, %6, %7, %5 at 0:3
    return %8
)");
}

TEST(function_value_call_emitter, check_and_call_have_the_position_of_the_call) {
    expect_code("func next() -> i32 { return 1; }\nfunc test(ref func(i32) f) {\nf(\nnext()\n); }", "test", R"(  block 0 (%0: address, %1: address):
    %2 = slot_address 0
    store address %2, 0, %0
    store address %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = load address %3, 8
    check_null %4 at 0:3
    %6 = call 0 at 0:4
    call_address 0, %4, %6, %5 at 0:3
    return
)");
}

TEST(function_value_call_emitter, result_in_memory) {
    expect_code("struct point { i32 x; i32 y; }\nfunc test(ref func(i32) -> point f) {\npoint p = f(1); }", "test", R"(  block 0 (%0: address, %1: address):
    %2 = slot_address 0
    store address %2, 0, %0
    store address %2, 8, %1
    %3 = slot_address 1
    %4 = slot_address 0
    %5 = load address %4, 0
    %6 = load address %4, 8
    check_null %5 at 0:3
    %7 = constant i32 1
    call_address 0, %5, %3, %7, %6 at 0:3
    return
)");
}

TEST(function_value_call_emitter, result_that_is_not_used) {
    expect_code("func test(ref func() -> string f) {\nf(); }", "test", R"(  block 0 (%0: address, %1: address):
    %2 = slot_address 0
    store address %2, 0, %0
    store address %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = load address %3, 8
    check_null %4 at 0:2
    %6, %7 = call_address 0, %4, %5 at 0:2
    %8 = slot_address 1
    store address %8, 0, %6
    %9 = slot_address 1
    %10 = load address %9, 0
    call 2, %10 at 0:2
    return
)");
}

TEST(function_value_call_emitter, result_of_a_call_is_called) {
    expect_code("func test(ref func() -> ref func(bool) f) {\nf()(true); }", "test", R"(  block 0 (%0: address, %1: address):
    %2 = slot_address 0
    store address %2, 0, %0
    store address %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = load address %3, 8
    check_null %4 at 0:2
    %6, %7 = call_address 0, %4, %5 at 0:2
    check_null %6 at 0:2
    %8 = constant bool true
    call_address 1, %6, %8, %7 at 0:2
    return
)");
}

TEST(function_value_call_emitter, value_in_an_element) {
    expect_code("func test(ref func()[] a) {\na[1](); }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = load i64 %3, 8
    check_null %4 at 0:2
    %6 = constant i64 1
    check_bounds %6, %5 at 0:2
    %7 = element_address %4, %6, 16
    %8 = load address %7, 0
    %9 = load address %7, 8
    check_null %8 at 0:2
    call_address 0, %8, %9 at 0:2
    return
)");
}

TEST(function_value_call_emitter, function_as_an_argument) {
    expect_code("func test(ref func(ref func()) f, ref func() g) {\nf(g); }", "test", R"(  block 0 (%0: address, %1: address, %2: address, %3: address):
    %4 = slot_address 0
    store address %4, 0, %0
    store address %4, 8, %1
    %5 = slot_address 1
    store address %5, 0, %2
    store address %5, 8, %3
    %6 = slot_address 0
    %7 = load address %6, 0
    %8 = load address %6, 8
    check_null %7 at 0:2
    %9 = slot_address 1
    %10 = load address %9, 0
    %11 = load address %9, 8
    call_address 0, %7, %10, %11, %8 at 0:2
    return
)");
}

TEST(function_value_call_emitter, the_same_signature_is_stored_once) {
    const emitted_source source("func test(ref func(i32) f, ref func(i32) g) { f(1); g(2); f(3); }");
    size_t count = 0;

    for (const auto &signature : source.program.signatures) {
        count += signature.has_object ? 1 : 0;
    }

    EXPECT_EQ(count, 1);
}
