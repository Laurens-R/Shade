//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <gtest/gtest.h>

#include "emitted_source.hpp"

//see /docs/compiler/code-generation/functions-as-values.md#creating-a-lambda
TEST(lambda_emitter, without_captures) {
    //the object of a lambda is its struct, also without captures. The release address has no value.
    expect_code("func test() { ref func() f := () { }; }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = slot_address 1
    %2 = function_address 1
    store address %0, 0, %2
    store address %0, 8, %1
    return
)");
    EXPECT_EQ(emitted_source("func test() { ref func() f := () { }; }").describe("<lambda 1:31 of test>::<call>"), R"(function 1 "<lambda 1:31 of test>::<call>" (object)
  slot 0: size 8, alignment 8

  block 0 (%0: address):
    %1 = slot_address 0
    store address %1, 0, %0
    return
)");
}

TEST(lambda_emitter, captures) {
    //a reference gets the address of the variable, and a copy its value
    expect_code("func test(i32 a, i32 b) { ref func() -> i32 f := [a, ref b]() -> i32 { return a + b; }; }", "test", R"(  block 0 (%0: i32, %1: i32):
    %2 = slot_address 0
    store i32 %2, 0, %0
    %3 = slot_address 1
    store i32 %3, 0, %1
    %4 = slot_address 2
    %5 = slot_address 3
    %6 = offset_address %5, 8
    %7 = slot_address 0
    %8 = load i32 %7, 0
    store i32 %6, 0, %8
    %9 = offset_address %5, 16
    %10 = slot_address 1
    %11 = constant i64 4
    store address %9, 0, %10
    store i64 %9, 8, %11
    %12 = function_address 1
    store address %4, 0, %12
    store address %4, 8, %5
    return
)");

    //the object comes after the parameters, and goes to the slot that a method uses for `this`
    EXPECT_EQ(emitted_source("func test(i32 a, i32 b) { ref func(i32) -> i32 f := [a, ref b](i32 x) -> i32 { return a + b + x; }; }").describe("<lambda 1:53 of test>::<call>"), R"(function 1 "<lambda 1:53 of test>::<call>" (i32, object) -> i32
  slot 0: size 4, alignment 4
  slot 1: size 8, alignment 8

  block 0 (%0: i32, %1: address):
    %2 = slot_address 0
    store i32 %2, 0, %0
    %3 = slot_address 1
    store address %3, 0, %1
    %4 = slot_address 1
    %5 = load address %4, 0
    %6 = offset_address %5, 8
    %7 = load i32 %6, 0
    %8 = slot_address 1
    %9 = load address %8, 0
    %10 = offset_address %9, 16
    %11 = load address %10, 0
    check_null %11 at 0:1
    %12 = load i32 %11, 0
    %13 = add i32 %7, %12
    %14 = slot_address 0
    %15 = load i32 %14, 0
    %16 = add i32 %13, %15
    return %16
)");
}

TEST(lambda_emitter, result_in_memory) {
    //the address of the result comes first
    EXPECT_EQ(emitted_source("struct point { i64 x; i64 y; i64 z; } func test() { ref func(i32) -> point f := (i32 x) -> point { return { x = x, y = 2, z = 3 }; }; }").describe("<lambda 1:81 of test>::<call>"), R"(function 1 "<lambda 1:81 of test>::<call>" (address, i32, object)
  slot 0: size 4, alignment 4
  slot 1: size 8, alignment 8

  block 0 (%0: address, %1: i32, %2: address):
    %3 = slot_address 0
    store i32 %3, 0, %1
    %4 = slot_address 1
    store address %4, 0, %2
    %5 = offset_address %0, 0
    %6 = slot_address 0
    %7 = load i32 %6, 0
    %8 = extend_signed i64 %7
    store i64 %5, 0, %8
    %9 = offset_address %0, 8
    %10 = constant i64 2
    store i64 %9, 0, %10
    %11 = offset_address %0, 16
    %12 = constant i64 3
    store i64 %11, 0, %12
    return
)");
}

TEST(lambda_emitter, this_in_a_lambda) {
    //`this` is a field of the lambda
    expect_code("struct counter { i32 total; func test() { () { total = 1; this.total = 2; }(); } }", "<lambda 1:43 of counter::test>::<call>", R"(  block 0 (%0: address):
    %1 = slot_address 0
    store address %1, 0, %0
    %2 = slot_address 0
    %3 = load address %2, 0
    %4 = load address %3, 8
    %5 = offset_address %4, 0
    %6 = constant i32 1
    store i32 %5, 0, %6
    %7 = slot_address 0
    %8 = load address %7, 0
    %9 = load address %8, 8
    %10 = offset_address %9, 0
    %11 = constant i32 2
    store i32 %10, 0, %11
    return
)");
    expect_code("struct counter { i32 total; func test() { () { total = 1; }(); } }", "counter::test", R"(  block 0 (%0: address):
    %1 = slot_address 0
    store address %1, 0, %0
    %2 = slot_address 1
    %3 = offset_address %2, 8
    %4 = slot_address 0
    %5 = load address %4, 0
    %6 = constant i64 4
    store address %3, 0, %5
    store i64 %3, 8, %6
    call 1, %2 at 0:1
    return
)");
}

TEST(lambda_emitter, called_immediately) {
    //the call has no check for null, and the arguments come after the struct
    expect_code("func test(i32 a) -> i32 { return [a](i32 x) -> i32 { return x + a; }(5); }", "test", R"(  block 0 (%0: i32):
    %1 = slot_address 0
    store i32 %1, 0, %0
    %2 = slot_address 1
    %3 = offset_address %2, 8
    %4 = slot_address 0
    %5 = load i32 %4, 0
    store i32 %3, 0, %5
    %6 = constant i32 5
    %7 = call 1, %6, %2 at 0:1
    return %7
)");
}

TEST(lambda_emitter, as_an_argument) {
    //the struct belongs to the block, and not to the statement
    expect_code("func g(ref func() f) { } func test(string s) { g([s]() { string t = s; }); s = null; }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 1
    %4 = offset_address %3, 8
    %5 = slot_address 0
    %6 = load address %5, 0
    %7 = load i64 %5, 8
    call 4, %6 at 0:1
    store address %4, 0, %6
    store i64 %4, 8, %7
    %8 = function_address 2
    call 0, %8, %3 at 0:1
    %9 = slot_address 0
    %10 = constant address 0
    %11 = constant i64 0
    %12 = load address %9, 0
    call 5, %12 at 0:1
    store address %9, 0, %10
    store i64 %9, 8, %11
    %13 = slot_address 1
    %14 = function_address 6
    %15 = constant i64 1
    call 7, %13, %14, %15 at 0:1
    %16 = slot_address 0
    %17 = load address %16, 0
    call 5, %17 at 0:1
    return
)");
}

TEST(lambda_emitter, optional_part) {
    //a flag tells whether the lambda exists
    expect_code("func test(bool b, string s) { ref func() f := b ? [s]() { string t = s; } : null; }", "test", R"(  block 0 (%0: bool, %1: address, %2: i64):
    %3 = slot_address 0
    store bool %3, 0, %0
    %4 = slot_address 1
    store address %4, 0, %1
    store i64 %4, 8, %2
    %15 = slot_address 4
    %16 = constant bool false
    store bool %15, 0, %16
    %5 = slot_address 2
    %6 = slot_address 0
    %7 = load bool %6, 0
    branch %7, block 1, block 2

  block 1:
    %10 = slot_address 3
    %11 = offset_address %10, 8
    %12 = slot_address 1
    %13 = load address %12, 0
    %14 = load i64 %12, 8
    call 3, %13 at 0:1
    store address %11, 0, %13
    store i64 %11, 8, %14
    %17 = slot_address 4
    %18 = constant bool true
    store bool %17, 0, %18
    %19 = function_address 1
    jump block 3(%19, %10)

  block 2:
    %20 = constant address 0
    %21 = constant address 0
    jump block 3(%20, %21)

  block 3 (%8: address, %9: address):
    store address %5, 0, %8
    store address %5, 8, %9
    %22 = slot_address 4
    %23 = load bool %22, 0
    branch %23, block 4, block 5

  block 4:
    %24 = slot_address 3
    %25 = function_address 4
    %26 = constant i64 1
    call 5, %24, %25, %26 at 0:1
    jump block 5

  block 5:
    %27 = slot_address 1
    %28 = load address %27, 0
    call 6, %28 at 0:1
    return
)");
}

TEST(lambda_emitter, optional_condition) {
    //the flag gets its value before the first condition, because the second one may not run
    expect_code("func g(ref func() f) -> bool { return true; } func test(bool b, string s) { if (b) { } else if (g([s]() { string t = s; })) { } }", "test", R"(  block 0 (%0: bool, %1: address, %2: i64):
    %3 = slot_address 0
    store bool %3, 0, %0
    %4 = slot_address 1
    store address %4, 0, %1
    store i64 %4, 8, %2
    %12 = slot_address 3
    %13 = constant bool false
    store bool %12, 0, %13
    %5 = slot_address 0
    %6 = load bool %5, 0
    branch %6, block 1, block 2

  block 1:
    jump block 3

  block 2:
    %7 = slot_address 2
    %8 = offset_address %7, 8
    %9 = slot_address 1
    %10 = load address %9, 0
    %11 = load i64 %9, 8
    call 4, %10 at 0:1
    store address %8, 0, %10
    store i64 %8, 8, %11
    %14 = slot_address 3
    %15 = constant bool true
    store bool %14, 0, %15
    %16 = function_address 2
    %17 = call 0, %16, %7 at 0:1
    branch %17, block 4, block 3

  block 3:
    %18 = slot_address 3
    %19 = load bool %18, 0
    branch %19, block 5, block 6

  block 4:
    jump block 3

  block 5:
    %20 = slot_address 2
    %21 = function_address 5
    %22 = constant i64 1
    call 6, %20, %21, %22 at 0:1
    jump block 6

  block 6:
    %23 = slot_address 1
    %24 = load address %23, 0
    call 7, %24 at 0:1
    return
)");
}

TEST(lambda_emitter, condition_of_a_loop) {
    //the lambda is released after each condition
    expect_code("func g(ref func() f) -> bool { return true; } func test(string s) { while (g([s]() { string t = s; })) { } }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    jump block 1

  block 1:
    %3 = slot_address 1
    %4 = offset_address %3, 8
    %5 = slot_address 0
    %6 = load address %5, 0
    %7 = load i64 %5, 8
    call 4, %6 at 0:1
    store address %4, 0, %6
    store i64 %4, 8, %7
    %8 = function_address 2
    %9 = call 0, %8, %3 at 0:1
    %10 = slot_address 1
    %11 = function_address 5
    %12 = constant i64 1
    call 6, %10, %11, %12 at 0:1
    branch %9, block 2, block 3

  block 2:
    jump block 1

  block 3:
    %13 = slot_address 0
    %14 = load address %13, 0
    call 7, %14 at 0:1
    return
)");
}

TEST(lambda_emitter, module_level_statement) {
    //the struct is in the memory of the module variables, because it exists until the end of the program
    expect_code("i32 a = 1; ref func() -> i32 f := [a]() -> i32 { return a; };", "", R"(  block 0:
    %0 = variable_address 0
    %1 = constant i32 1
    store i32 %0, 0, %1
    %2 = variable_address 1
    %3 = variable_address 2
    %4 = offset_address %3, 8
    %5 = variable_address 0
    %6 = load i32 %5, 0
    store i32 %4, 0, %6
    %7 = function_address 0
    store address %2, 0, %7
    store address %2, 8, %3
    return
)");
}

TEST(lambda_emitter, move_of_a_captured_variable) {
    //the zero value stays behind in the variable that the lambda refers to
    expect_code("func test(i32 a) { () { i32 b <- a; }(); }", "<lambda 1:20 of test>::<call>", R"(  block 0 (%0: address):
    %1 = slot_address 0
    store address %1, 0, %0
    %2 = slot_address 1
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = offset_address %4, 8
    %6 = load address %5, 0
    check_null %6 at 0:1
    %7 = load i32 %6, 0
    %8 = constant i32 0
    store i32 %6, 0, %8
    store i32 %2, 0, %7
    return
)");

    //it also stays behind if the function around the lambda moves the variable
    expect_code("func test(i32 a) { ref func() -> i32 f := () -> i32 { return a; }; i32 b <- a; }", "test", R"(  block 0 (%0: i32):
    %1 = slot_address 0
    store i32 %1, 0, %0
    %2 = slot_address 1
    %3 = slot_address 2
    %4 = offset_address %3, 8
    %5 = slot_address 0
    %6 = constant i64 4
    store address %4, 0, %5
    store i64 %4, 8, %6
    %7 = function_address 1
    store address %2, 0, %7
    store address %2, 8, %3
    %8 = slot_address 3
    %9 = slot_address 0
    %10 = load i32 %9, 0
    %11 = constant i32 0
    store i32 %9, 0, %11
    store i32 %8, 0, %10
    return
)");
}

TEST(lambda_emitter, return_of_a_captured_variable) {
    //the lambda can still be called by the destructor of another variable, so the zero value is left behind as with `<-`
    expect_code("func test(string s) -> string { ref func() -> string f := () -> string { return s; }; return s; }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 1
    %4 = slot_address 2
    %5 = offset_address %4, 8
    %6 = slot_address 0
    %7 = constant i64 16
    store address %5, 0, %6
    store i64 %5, 8, %7
    %8 = function_address 1
    store address %3, 0, %8
    store address %3, 8, %4
    %9 = slot_address 0
    %10 = load address %9, 0
    %11 = load i64 %9, 8
    %12 = constant i64 16
    clear_memory %9, %12
    %13 = slot_address 0
    %14 = load address %13, 0
    call 3, %14 at 0:1
    return %10, %11
)");
}

TEST(lambda_emitter, constant_around_a_lambda) {
    //the reference refers to a copy of the constant, and not to `b`, which has the same index
    expect_code("func g(const ref i32 x) { } func test() { const i32 a = 5; []() { i32 b = 1; g(a); g(b); }(); }", "<lambda 1:60 of test>::<call>", R"(  block 0 (%0: address):
    %1 = slot_address 0
    store address %1, 0, %0
    %2 = slot_address 1
    %3 = constant i32 1
    store i32 %2, 0, %3
    %4 = slot_address 2
    %5 = constant i32 5
    store i32 %4, 0, %5
    %6 = constant i64 4
    call 0, %4, %6 at 0:1
    %7 = slot_address 1
    %8 = constant i64 4
    call 0, %7, %8 at 0:1
    return
)");
}

TEST(lambda_emitter, owner_without_captures) {
    //there is nothing to release in the lambda, so its release address is null
    expect_code("func test() {\nowned ref func() f :=\n() { }; }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i64 8
    %2 = call_runtime allocate, %1 at 0:3
    %3 = constant address 0
    %4 = not_equal address %2, %3
    check %4, no_memory_left at 0:3
    %5 = constant address 0
    store address %2, 0, %5
    %6 = function_address 1
    store address %0, 0, %6
    store address %0, 8, %2
    %7 = slot_address 0
    %8 = load address %7, 8
    call 4, %8 at 0:2
    return
)");
}

TEST(lambda_emitter, owner_with_captures) {
    //the struct is made in a slot first. The block belongs to the line of the lambda.
    expect_code("func test(i32 a, string b) -> owned ref func() -> i32 {\nreturn\n[a, b]() -> i32 { string c = b; return a; }; }", "test", R"(  block 0 (%0: i32, %1: address, %2: i64):
    %3 = slot_address 0
    store i32 %3, 0, %0
    %4 = slot_address 1
    store address %4, 0, %1
    store i64 %4, 8, %2
    %5 = slot_address 2
    %6 = offset_address %5, 8
    %7 = slot_address 0
    %8 = load i32 %7, 0
    store i32 %6, 0, %8
    %9 = offset_address %5, 16
    %10 = slot_address 1
    %11 = load address %10, 0
    %12 = load i64 %10, 8
    call 3, %11 at 0:3
    store address %9, 0, %11
    store i64 %9, 8, %12
    %13 = constant i64 32
    %14 = call_runtime allocate, %13 at 0:3
    %15 = constant address 0
    %16 = not_equal address %14, %15
    check %16, no_memory_left at 0:3
    %17 = function_address 4
    store address %14, 0, %17
    %18 = offset_address %14, 8
    %19 = offset_address %5, 8
    %20 = constant i64 24
    copy_memory %18, %19, %20
    %21 = function_address 1
    %22 = slot_address 1
    %23 = load address %22, 0
    call 5, %23 at 0:3
    return %21, %14
)");
}

TEST(lambda_emitter, new_value_for_an_owner) {
    //the captures are calculated first, then the old lambda is released, and then there is memory for the new one
    expect_code("func test(owned ref func() f, i32 a) {\nf\n:=\n[a]() { i32 b = a; }; }", "test", R"(  block 0 (%0: address, %1: address, %2: i32):
    %3 = slot_address 0
    store address %3, 0, %0
    store address %3, 8, %1
    %4 = slot_address 1
    store i32 %4, 0, %2
    %5 = slot_address 0
    %6 = slot_address 2
    %7 = offset_address %6, 8
    %8 = slot_address 1
    %9 = load i32 %8, 0
    store i32 %7, 0, %9
    %10 = load address %5, 8
    %11 = constant address 0
    store address %5, 0, %11
    store address %5, 8, %11
    call 4, %10 at 0:3
    %12 = constant i64 16
    %13 = call_runtime allocate, %12 at 0:4
    %14 = constant address 0
    %15 = not_equal address %13, %14
    check %15, no_memory_left at 0:4
    %16 = constant address 0
    store address %13, 0, %16
    %17 = offset_address %13, 8
    %18 = offset_address %6, 8
    %19 = constant i64 8
    copy_memory %17, %18, %19
    %20 = function_address 1
    store address %5, 0, %20
    store address %5, 8, %13
    %21 = slot_address 0
    %22 = load address %21, 8
    call 4, %22 at 0:4
    return
)");
}

TEST(lambda_emitter, one_of_two_branches_has_an_owner) {
    expect_code("func test(bool b) -> owned ref func() { return b ? () { } : null; }", "test", R"(  block 0 (%0: bool):
    %1 = slot_address 0
    store bool %1, 0, %0
    %2 = slot_address 0
    %3 = load bool %2, 0
    branch %3, block 1, block 2

  block 1:
    %6 = constant i64 8
    %7 = call_runtime allocate, %6 at 0:1
    %8 = constant address 0
    %9 = not_equal address %7, %8
    check %9, no_memory_left at 0:1
    %10 = constant address 0
    store address %7, 0, %10
    %11 = function_address 1
    jump block 3(%11, %7)

  block 2:
    %12 = constant address 0
    %13 = constant address 0
    jump block 3(%12, %13)

  block 3 (%4: address, %5: address):
    return %4, %5
)");
}

TEST(lambda_emitter, temporary_owner) {
    expect_code("func make() -> owned ref func(i32) { return null; } func test() { make()(5); }", "test", R"(  block 0:
    %0, %1 = call 0 at 0:1
    %2 = slot_address 0
    store address %2, 8, %1
    check_null %0 at 0:1
    %3 = constant i32 5
    call_address 0, %0, %3, %1 at 0:1
    %4 = slot_address 0
    %5 = load address %4, 8
    call 4, %5 at 0:1
    return
)");
}

TEST(lambda_emitter, returned_lambda_without_an_owner) {
    //the lambda belongs to the block, and the other branch is a value that exists longer
    expect_code("func test(bool b, ref func() f) -> ref func() { return b ? () { } : f; }", "test", R"(  block 0 (%0: bool, %1: address, %2: address):
    %3 = slot_address 0
    store bool %3, 0, %0
    %4 = slot_address 1
    store address %4, 0, %1
    store address %4, 8, %2
    %5 = slot_address 0
    %6 = load bool %5, 0
    branch %6, block 1, block 2

  block 1:
    %9 = slot_address 2
    %10 = function_address 1
    jump block 3(%10, %9)

  block 2:
    %11 = slot_address 1
    %12 = load address %11, 0
    %13 = load address %11, 8
    jump block 3(%12, %13)

  block 3 (%7: address, %8: address):
    return %7, %8
)");
}
