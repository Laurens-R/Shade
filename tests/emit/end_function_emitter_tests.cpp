//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <string_view>

#include <gtest/gtest.h>

#include "emitted_source.hpp"

namespace {
    constexpr std::string_view end_function = "release variables of modules";
}

TEST(end_function_emitter, only_if_there_is_something_to_release) {
    EXPECT_FALSE(emitted_source("").program.end_function.has_value());
    EXPECT_FALSE(emitted_source("struct point { i32 x; } i32 a; point b; ref point c := b; ref point d := { x = 1 }; i32[] e;").program.end_function.has_value());
    //these belong to a block or to a function
    EXPECT_FALSE(emitted_source("struct file { destructor() { } } { file a; } func main() { file b; }").program.end_function.has_value());
    //the end of the statements is never reached
    EXPECT_FALSE(emitted_source("struct file { destructor() { } } file a; exit 1;").program.end_function.has_value());
    EXPECT_TRUE(emitted_source("struct file { destructor() { } } file a;").program.end_function.has_value());
    EXPECT_TRUE(emitted_source("owned i32[] a;").program.end_function.has_value());
}

TEST(end_function_emitter, reverse_order_with_the_lines_of_the_declarations) {
    //null is stored in an owner first, because the destructor of another variable can still use it
    expect_code("struct file { destructor() { } } struct point { i32 x; }\nfile a;\nowned ref point b;\nmodule m {\nowned ref file c; }\nowned i32[] d;", end_function, R"(  block 0:
    %0 = variable_address 2
    %1 = load address %0, 0
    %2 = load i64 %0, 8
    %3 = constant address 0
    store address %0, 0, %3
    call_runtime free_block, %1 at 0:6
    %4 = variable_address 3
    %5 = load address %4, 0
    %6 = constant address 0
    store address %4, 0, %6
    %7 = function_address 3
    %8 = constant i64 1
    call 4, %5, %7, %8 at 0:5
    %9 = variable_address 1
    %10 = load address %9, 0
    %11 = constant address 0
    store address %9, 0, %11
    call_runtime free_block, %10 at 0:3
    %12 = variable_address 0
    %13 = function_address 3
    %14 = constant i64 1
    call 5, %12, %13, %14 at 0:2
    return
)");
}

TEST(end_function_emitter, flag_of_a_variable_without_a_zero_value) {
    constexpr std::string_view source = "struct file { constructor(i32 n) { } destructor() { } }\nfile a = file(1);\nfile b <- a;\na = file(2);";

    expect_code(source, "", R"(  block 0:
    %0 = variable_address 0
    %1 = constant i32 1
    call 0, %0, %1 at 0:2
    %2 = variable_address 2
    %3 = constant bool true
    store bool %2, 0, %3
    %4 = variable_address 1
    %5 = variable_address 0
    %6 = variable_address 2
    %7 = constant bool false
    store bool %6, 0, %7
    %8 = variable_address 0
    %9 = slot_address 0
    %10 = constant i32 2
    call 0, %9, %10 at 0:4
    %11 = slot_address 1
    %12 = variable_address 2
    %13 = load bool %12, 0
    branch %13, block 1, block 2

  block 1:
    %14 = function_address 3
    %15 = constant i64 1
    call 4, %11, %14, %15 at 0:4
    jump block 2

  block 2:
    %16 = variable_address 2
    %17 = constant bool true
    store bool %16, 0, %17
    return
)");
    expect_code(source, end_function, R"(  block 0:
    %0 = variable_address 1
    %1 = function_address 3
    %2 = constant i64 1
    call 4, %0, %1, %2 at 0:3
    %3 = variable_address 2
    %4 = load bool %3, 0
    branch %4, block 1, block 2

  block 1:
    %5 = variable_address 0
    %6 = function_address 3
    %7 = constant i64 1
    call 4, %5, %6, %7 at 0:2
    jump block 2

  block 2:
    return
)");
}

TEST(end_function_emitter, struct_that_a_function_uses) {
    //the object is replaced by null, and the other field gets its default value
    expect_code("struct point { } struct holder { i32 x = 5; owned ref point p; } func use() { a.x = 1; }\nholder a = { p := null };", end_function, R"(  block 0:
    %0 = variable_address 0
    %1 = offset_address %0, 8
    %2 = load address %1, 0
    %3 = constant address 0
    store address %1, 0, %3
    call_runtime free_block, %2 at 0:2
    %4 = offset_address %0, 0
    %5 = constant i32 5
    store i32 %4, 0, %5
    return
)");
}

TEST(end_function_emitter, struct_with_a_destructor_that_a_function_uses) {
    //the state changes before the release
    expect_code("struct file { i32 x; destructor() { } } func use() { a.x = 1; }\nfile a = { x = 1 };", end_function, R"(  block 0:
    %0 = variable_address 0
    %1 = variable_address 1
    %2 = constant bool false
    store bool %1, 0, %2
    %3 = function_address 4
    %4 = constant i64 1
    call 5, %0, %3, %4 at 0:2
    return
)");
}

TEST(end_function_emitter, strings) {
    //a function that a destructor calls later can still use the variables, so these have their zero value again
    expect_code("struct person { i32 id = 5; string name = \"x\"; string city; }\nperson a;\nstring b; func test() { a.id = 1; b = null; }", "release variables of modules", R"(  block 0:
    %0 = variable_address 1
    %1 = load address %0, 0
    %2 = constant address 0
    store address %0, 0, %2
    call 2, %1 at 0:3
    %3 = variable_address 0
    %4 = offset_address %3, 24
    %5 = load address %4, 0
    %6 = constant address 0
    store address %4, 0, %6
    call 2, %5 at 0:2
    %7 = offset_address %3, 8
    %8 = load address %7, 0
    %9 = constant address 0
    store address %7, 0, %9
    call 2, %8 at 0:2
    %10 = offset_address %3, 0
    %11 = constant i32 5
    store i32 %10, 0, %11
    %12 = offset_address %3, 8
    %13 = data_address 0
    %14 = constant i64 1
    store address %12, 0, %13
    store i64 %12, 8, %14
    return
)");
}
