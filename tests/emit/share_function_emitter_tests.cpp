//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <cstddef>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "emitted_source.hpp"

namespace {
    constexpr std::string_view types = "struct person { i32 id; string name; } struct team { person first; string[3] names; person[2] members; i32 count; }\n";
}

TEST(share_function_emitter, functions_of_a_struct) {
    expect_code(std::string(types) + "func test(team t) { team u = t; }", "test", R"(  block 0 (%0: address):
    %1 = slot_address 0
    %2 = constant i64 128
    copy_memory %1, %0, %2
    call 2, %1 at 0:2
    %3 = slot_address 0
    %4 = function_address 3
    %5 = constant i64 6
    call 4, %3, %4, %5 at 0:2
    %6 = function_address 3
    %7 = constant i64 6
    call 4, %0, %6, %7 at 0:2
    return
)");
    expect_code(std::string(types) + "func test(team t) { team u = t; }", "share texts of team", R"(  block 0 (%0: address):
    %1 = offset_address %0, 0
    call 5, %1 at 0:0
    %2 = offset_address %0, 24
    %3 = constant i64 3
    call 6, %2, %3 at 0:0
    %4 = offset_address %0, 72
    %5 = constant i64 2
    call 7, %4, %5 at 0:0
    return
)");
    expect_code(std::string(types) + "func test(team t) { team u = t; }", "share texts of person", R"(  block 0 (%0: address):
    %1 = offset_address %0, 8
    %2 = load address %1, 0
    call 8, %2 at 0:0
    return
)");
}

TEST(share_function_emitter, functions_of_elements) {
    expect_code(std::string(types) + "func test(team t) { team u = t; }", "share texts of elements of string", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    %3 = constant i64 0
    store i64 %2, 0, %3
    jump block 1

  block 1:
    %4 = load i64 %2, 0
    %5 = less_unsigned i64 %4, %1
    branch %5, block 2, block 4

  block 2:
    %6 = element_address %0, %4, 16
    %7 = load address %6, 0
    call 8, %7 at 0:0
    jump block 3

  block 3:
    %8 = constant i64 1
    %9 = add i64 %4, %8
    store i64 %2, 0, %9
    jump block 1

  block 4:
    return
)");
    expect_code(std::string(types) + "func test(team t) { team u = t; }", "share texts of elements of person", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    %3 = constant i64 0
    store i64 %2, 0, %3
    jump block 1

  block 1:
    %4 = load i64 %2, 0
    %5 = less_unsigned i64 %4, %1
    branch %5, block 2, block 4

  block 2:
    %6 = element_address %0, %4, 24
    call 5, %6 at 0:0
    jump block 3

  block 3:
    %7 = constant i64 1
    %8 = add i64 %4, %7
    store i64 %2, 0, %8
    jump block 1

  block 4:
    return
)");
}

TEST(share_function_emitter, one_function_for_arrays_of_every_length) {
    const emitted_source source("func test(string[2] a, string[3] b, owned string[] c) { string[2] d = a; string[3] e = b; d = c; }");
    size_t count = 0;

    for (const auto &function : source.program.functions) {
        count += function.name.starts_with("share texts of");
    }

    EXPECT_EQ(count, 1);
}

TEST(share_function_emitter, values_that_are_not_copied_have_no_function) {
    for (const std::string_view statements : {"team a;", "team a; team b <- a;", "person a = { id = 1, name = \"x\" }; person b = { id = 2, name = a.name };", "ref person a := null; ref person b := a;"}) {
        const emitted_source source(std::string(types) + "func test() { " + std::string(statements) + " }");

        for (const auto &function : source.program.functions) {
            EXPECT_FALSE(function.name.starts_with("share texts of")) << statements;
        }
    }
}

TEST(share_function_emitter, replacing_through_a_reference) {
    //the new texts are shared first. Nothing happens for the same place, because the release stores null in it
    expect_code(std::string(types) + "func test(ref person a, ref person b) {\na = b; }", "test", R"(  block 0 (%0: address, %1: i64, %2: address, %3: i64):
    %4 = slot_address 0
    store address %4, 0, %0
    store i64 %4, 8, %1
    %5 = slot_address 1
    store address %5, 0, %2
    store i64 %5, 8, %3
    %6 = slot_address 0
    %7 = load address %6, 0
    check_null %7 at 0:3
    %8 = slot_address 1
    %9 = load address %8, 0
    check_null %9 at 0:3
    %10 = not_equal address %7, %9
    branch %10, block 1, block 2

  block 1:
    call 2, %9 at 0:3
    %11 = function_address 3
    %12 = constant i64 1
    call 4, %7, %11, %12 at 0:3
    %13 = constant i64 24
    copy_memory %7, %9, %13
    jump block 2

  block 2:
    return
)");
}

TEST(share_function_emitter, replacing_the_elements_of_an_array) {
    expect_code(std::string(types) + "func test(owned string[] a, string[2] b) {\nb = a; }", "test", R"(  block 0 (%0: address, %1: i64, %2: address):
    %3 = slot_address 0
    store address %3, 0, %0
    store i64 %3, 8, %1
    %4 = slot_address 0
    %5 = load address %4, 0
    %6 = load i64 %4, 8
    check_null %5 at 0:3
    %7 = constant i64 2
    %8 = equal i64 %7, %6
    check %8, different_number_of_elements at 0:3
    %9 = not_equal address %2, %5
    branch %9, block 1, block 2

  block 1:
    call 2, %5, %6 at 0:3
    %10 = function_address 3
    %11 = constant i64 1
    %12 = multiply i64 %7, %11
    call 4, %2, %10, %12 at 0:3
    %13 = constant i64 16
    %14 = multiply i64 %7, %13
    copy_memory %2, %5, %14
    jump block 2

  block 2:
    %15 = function_address 3
    %16 = constant i64 2
    call 4, %2, %15, %16 at 0:3
    %17 = slot_address 0
    %18 = load address %17, 0
    %19 = load i64 %17, 8
    %20 = function_address 3
    %21 = constant i64 1
    %22 = multiply i64 %19, %21
    call 5, %18, %20, %22 at 0:3
    return
)");
}

TEST(share_function_emitter, replacing_an_element) {
    //an element is a text, so it needs no function of its type
    expect_code(std::string(types) + "func test(string[2] a) { a[1] = a[0]; }", "test", R"(  block 0 (%0: address):
    %1 = constant i64 1
    %2 = constant i64 2
    check_bounds %1, %2 at 0:2
    %3 = element_address %0, %1, 16
    %4 = constant i64 0
    %5 = constant i64 2
    check_bounds %4, %5 at 0:2
    %6 = element_address %0, %4, 16
    %7 = load address %6, 0
    %8 = load i64 %6, 8
    call 2, %7 at 0:2
    %9 = load address %3, 0
    call 3, %9 at 0:2
    store address %3, 0, %7
    store i64 %3, 8, %8
    %10 = function_address 4
    %11 = constant i64 2
    call 5, %0, %10, %11 at 0:2
    return
)");
}

TEST(share_function_emitter, loop_over_strings) {
    expect_code(std::string(types) + "func test(string[2] a) {\nforeach (string s in a) { } }", "test", R"(  block 0 (%0: address):
    %1 = slot_address 1
    %2 = constant i64 0
    store i64 %1, 0, %2
    jump block 1

  block 1:
    %3 = load i64 %1, 0
    %4 = constant i64 2
    %5 = less_unsigned i64 %3, %4
    branch %5, block 2, block 4

  block 2:
    %6 = element_address %0, %3, 16
    %7 = slot_address 0
    %8 = load address %6, 0
    call 2, %8 at 0:3
    %9 = load address %6, 0
    %10 = load i64 %6, 8
    %11 = slot_address 0
    store address %11, 0, %9
    store i64 %11, 8, %10
    %12 = slot_address 0
    %13 = load address %12, 0
    call 3, %13 at 0:3
    jump block 3

  block 3:
    %14 = constant i64 1
    %15 = add i64 %3, %14
    store i64 %1, 0, %15
    jump block 1

  block 4:
    %16 = function_address 4
    %17 = constant i64 2
    call 5, %0, %16, %17 at 0:3
    return
)");
}

TEST(share_function_emitter, returned_parameter) {
    //it is moved, so nothing is shared
    expect_code(std::string(types) + "func test(person a) -> person { return a; }", "test", R"(  block 0 (%0: address, %1: address):
    %2 = slot_address 0
    %3 = constant bool true
    store bool %2, 0, %3
    %4 = constant i64 24
    copy_memory %0, %1, %4
    %5 = slot_address 0
    %6 = constant bool false
    store bool %5, 0, %6
    %7 = slot_address 0
    %8 = load bool %7, 0
    branch %8, block 1, block 2

  block 1:
    %9 = function_address 2
    %10 = constant i64 1
    call 3, %1, %9, %10 at 0:2
    jump block 2

  block 2:
    return
)");
}
