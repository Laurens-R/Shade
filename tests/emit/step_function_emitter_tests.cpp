//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <algorithm>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "emitted_source.hpp"

TEST(step_function_emitter, owned_object_with_steps) {
    expect_code("struct node { i32 value; owned ref node next; } func test(owned ref node a) { }", "release step of node", R"(  block 0 (%0: address, %1: i64):
    %2 = offset_address %0, 8
    %3 = load address %2, 0
    %4 = constant address 0
    store address %2, 0, %4
    %5 = function_address 2
    %6 = constant i64 1
    call_runtime add_released, %3, %5, %6 at 0:0
    return
)");
}

TEST(step_function_emitter, owned_object_without_steps) {
    expect_code("struct point { } struct node { i32 value; owned ref point p; } func test(owned ref node a) { }", "release step of node", R"(  block 0 (%0: address, %1: i64):
    %2 = offset_address %0, 8
    %3 = load address %2, 0
    %4 = constant address 0
    store address %2, 0, %4
    call_runtime free_block, %3 at 0:0
    return
)");
}

TEST(step_function_emitter, destructor_and_fields) {
    const emitted_source source("struct point { }\nstruct part { owned ref point a; i32 b; owned ref point c; }\nstruct whole { part p; i32 x; owned ref point d;\ndestructor() {\n} }\nfunc test(whole a) { }");

    EXPECT_EQ(source.describe_code("release step of whole"), R"(  block 0 (%0: address, %1: i64):
    %2 = constant i64 3
    %3 = less_unsigned i64 %2, %1
    branch %3, block 1, block 2

  block 1:
    call 0, %0 at 0:5
    return

  block 2:
    %4 = constant i64 2
    %5 = less_unsigned i64 %4, %1
    branch %5, block 3, block 4

  block 3:
    %6 = constant i64 2
    %7 = subtract i64 %1, %6
    %8 = offset_address %0, 48
    %9 = load address %8, 0
    %10 = constant address 0
    store address %8, 0, %10
    call_runtime free_block, %9 at 0:0
    return

  block 4:
    %11 = offset_address %0, 0
    call 5, %11, %1 at 0:0
    return
)");
    EXPECT_NE(source.describe_code("release step of part"), "<no function>");
}

TEST(step_function_emitter, struct_with_only_a_destructor) {
    expect_code("struct file {\ndestructor() { } } func test(file a) { }", "release step of file", R"(  block 0 (%0: address, %1: i64):
    call 0, %0 at 0:2
    return
)");
}

TEST(step_function_emitter, elements) {
    expect_code("struct pair { i64 x; owned ref pair a; owned ref pair b; } func test(pair[10] a) { }", "release step of elements of pair", R"(  block 0 (%0: address, %1: i64):
    %2 = constant i64 1
    %3 = subtract i64 %1, %2
    %4 = constant i64 2
    %5 = divide_unsigned i64 %3, %4
    %6 = remainder_unsigned i64 %3, %4
    %7 = add i64 %6, %2
    %8 = element_address %0, %5, 40
    call 4, %8, %7 at 0:0
    return
)");
}

TEST(step_function_emitter, owned_array_in_a_struct) {
    expect_code("struct box { owned i32[][] rows; owned i32[] numbers; } func test(box a) { }", "release step of box", R"(  block 0 (%0: address, %1: i64):
    %2 = constant i64 1
    %3 = less_unsigned i64 %2, %1
    branch %3, block 1, block 2

  block 1:
    %4 = constant i64 1
    %5 = subtract i64 %1, %4
    %6 = offset_address %0, 16
    %7 = load address %6, 0
    %8 = constant address 0
    store address %6, 0, %8
    call_runtime free_block, %7 at 0:0
    return

  block 2:
    %9 = offset_address %0, 0
    %10 = load address %9, 0
    %11 = constant address 0
    store address %9, 0, %11
    %12 = function_address 4
    %13 = load i64 %9, 8
    %14 = constant i64 1
    %15 = multiply i64 %13, %14
    call_runtime add_released, %10, %12, %15 at 0:0
    return
)");
}

TEST(step_function_emitter, rows) {
    expect_code("func test(owned i32[][] a) { }", "release step of elements of owned i32[]", R"(  block 0 (%0: address, %1: i64):
    %2 = constant i64 1
    %3 = subtract i64 %1, %2
    %4 = constant i64 1
    %5 = divide_unsigned i64 %3, %4
    %6 = remainder_unsigned i64 %3, %4
    %7 = add i64 %6, %2
    %8 = element_address %0, %5, 16
    %9 = load address %8, 0
    %10 = constant address 0
    store address %8, 0, %10
    call_runtime free_block, %9 at 0:0
    return
)");
}

TEST(step_function_emitter, each_type_has_one_function) {
    const emitted_source source("struct file { destructor() { } } struct box<T> { owned ref T value; } func test(file a, file b, file[2] c, file[3] d, file[3][2] e, box<file> f, box<i32> g, owned ref file h) { }");
    std::vector<std::string> names;

    for (const auto &function : source.program.functions) {
        if (function.name.starts_with("release step")) {
            names.push_back(function.name.substr(16));
        }
    }

    std::ranges::sort(names);
    EXPECT_EQ(names, (std::vector<std::string>{"box<file>", "box<i32>", "elements of file", "elements of file[2]", "file"}));
}

TEST(step_function_emitter, only_for_what_is_released) {
    const emitted_source source("struct point { i32 x; } struct file { destructor() { } } struct node { owned ref file f; } func test(ref file a, ptr node b, owned ref point c) { }");
    std::vector<std::string> names;

    //the host can release every struct, also if the program does not
    for (const auto &function : source.program.functions) {
        if (function.name.starts_with("release step")) {
            names.push_back(function.name);
        }
    }

    std::ranges::sort(names);
    EXPECT_EQ(names, (std::vector<std::string>{"release step of file", "release step of node"}));
}

TEST(step_function_emitter, strings) {
    //a destructor that can still reach the string finds null
    expect_code("struct person { i32 id; string name; }\nfunc test(person a) { }", "release step of person", R"(  block 0 (%0: address, %1: i64):
    %2 = offset_address %0, 8
    %3 = load address %2, 0
    %4 = constant address 0
    store address %2, 0, %4
    call 4, %3 at 0:0
    return
)");
    expect_code("func test(string[2] a) { a[1] = a[0]; }", "release step of elements of string", R"(  block 0 (%0: address, %1: i64):
    %2 = constant i64 1
    %3 = subtract i64 %1, %2
    %4 = constant i64 1
    %5 = divide_unsigned i64 %3, %4
    %6 = remainder_unsigned i64 %3, %4
    %7 = add i64 %6, %2
    %8 = element_address %0, %5, 16
    %9 = load address %8, 0
    %10 = constant address 0
    store address %8, 0, %10
    call 3, %9 at 0:0
    return
)");
}

TEST(step_function_emitter, function_value_with_an_owner) {
    const emitted_source source("struct s { i32 x; owned ref func() f; } func test(s a) { }");

    EXPECT_EQ(source.describe_code("release step of s"), R"(  block 0 (%0: address, %1: i64):
    %2 = offset_address %0, 8
    %3 = load address %2, 8
    %4 = constant address 0
    store address %2, 0, %4
    store address %2, 8, %4
    %5 = constant address 0
    %6 = not_equal address %3, %5
    branch %6, block 1, block 2

  block 1:
    %7 = load address %3, 0
    %9 = constant address 0
    %10 = not_equal address %7, %9
    %11 = constant i64 1
    %12 = constant i64 0
    branch %10, block 3(%11), block 3(%12)

  block 2:
    return

  block 3 (%8: i64):
    call_runtime add_released, %3, %7, %8 at 0:0
    jump block 2
)");
}

TEST(step_function_emitter, elements_that_are_function_values) {
    const emitted_source source("func test(owned ref func()[] a) { }");

    EXPECT_EQ(source.describe_code("release step of elements of owned ref func()"), R"(  block 0 (%0: address, %1: i64):
    %2 = constant i64 1
    %3 = subtract i64 %1, %2
    %4 = constant i64 1
    %5 = divide_unsigned i64 %3, %4
    %6 = remainder_unsigned i64 %3, %4
    %7 = add i64 %6, %2
    %8 = element_address %0, %5, 16
    %9 = load address %8, 8
    %10 = constant address 0
    store address %8, 0, %10
    store address %8, 8, %10
    %11 = constant address 0
    %12 = not_equal address %9, %11
    branch %12, block 1, block 2

  block 1:
    %13 = load address %9, 0
    %15 = constant address 0
    %16 = not_equal address %13, %15
    %17 = constant i64 1
    %18 = constant i64 0
    branch %16, block 3(%17), block 3(%18)

  block 2:
    return

  block 3 (%14: i64):
    call_runtime add_released, %9, %13, %14 at 0:0
    jump block 2
)");
}

TEST(step_function_emitter, lambda) {
    //one step releases every string, from the last captured variable to the first. `n` has nothing to release.
    const emitted_source source("struct words { string a; string b; } func test(string s, i32 n, words w) -> owned ref func() { return [s, n, w]() { string t = s + w.a; i32 m = n; }; }");

    EXPECT_EQ(source.describe_code("release step of <lambda 1:103 of test>"), R"(  block 0 (%0: address, %1: i64):
    %2 = offset_address %0, 32
    %3 = constant i64 2
    jump block 1(%3)

  block 1 (%4: i64):
    call 6, %2, %4 at 0:0
    %5 = constant i64 1
    %6 = subtract i64 %4, %5
    %7 = constant i64 0
    %8 = not_equal i64 %6, %7
    branch %8, block 1(%6), block 2

  block 2:
    %9 = offset_address %0, 8
    %10 = constant i64 1
    %11 = load address %9, 0
    %12 = constant address 0
    store address %9, 0, %12
    call 8, %11 at 0:0
    return
)");
}

TEST(step_function_emitter, lambda_without_strings) {
    const emitted_source source("func test(i32 n) -> owned ref func() { return [n]() { i32 m = n; }; }");
    EXPECT_TRUE(std::ranges::none_of(source.program.functions, [](const shade::bytecode_function &function) { return function.name.contains("release step"); }));
}
