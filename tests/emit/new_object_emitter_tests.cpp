//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_signature.hpp>

#include "emitted_source.hpp"

TEST(new_object_emitter, constructor) {
    expect_code("func get() -> i32 { return 1; } struct node { i32 value; constructor(i32 v) { value = v; } } func test() {\nowned ref node a :=\nnew node(get()); }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = call 0 at 0:3
    %2 = constant i64 4
    %3 = call_runtime allocate, %2 at 0:3
    %4 = constant address 0
    %5 = not_equal address %3, %4
    branch %5, block 1, block 2

  block 1:
    call 1, %3, %1 at 0:3
    jump block 2

  block 2:
    %6 = constant i64 4
    store address %0, 0, %3
    store i64 %0, 8, %6
    %7 = slot_address 0
    %8 = load address %7, 0
    call_runtime free_block, %8 at 0:2
    return
)");
}

TEST(new_object_emitter, list) {
    expect_code("struct point { i32 x; i32 y; }\nfunc test() { owned ref point a := new { x = 1, y = 2 }; }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = slot_address 1
    %2 = offset_address %1, 0
    %3 = constant i32 1
    store i32 %2, 0, %3
    %4 = offset_address %1, 4
    %5 = constant i32 2
    store i32 %4, 0, %5
    %6 = constant i64 8
    %7 = call_runtime allocate, %6 at 0:2
    %8 = constant address 0
    %9 = not_equal address %7, %8
    branch %9, block 1, block 2

  block 1:
    %10 = constant i64 8
    copy_memory %7, %1, %10
    jump block 2

  block 2:
    %11 = constant i64 8
    store address %0, 0, %7
    store i64 %0, 8, %11
    %12 = slot_address 0
    %13 = load address %12, 0
    call_runtime free_block, %13 at 0:2
    return
)");
}

TEST(new_object_emitter, zero_value) {
    expect_code("struct point { i32 x; i32 y; }\nfunc test() { owned ref point a := new point(); }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i64 8
    %2 = call_runtime allocate, %1 at 0:2
    %3 = constant address 0
    %4 = not_equal address %2, %3
    branch %4, block 1, block 2

  block 1:
    %5 = constant i64 8
    clear_memory %2, %5
    jump block 2

  block 2:
    %6 = constant i64 8
    store address %0, 0, %2
    store i64 %0, 8, %6
    %7 = slot_address 0
    %8 = load address %7, 0
    call_runtime free_block, %8 at 0:2
    return
)");
}

TEST(new_object_emitter, struct_without_fields) {
    expect_code("struct empty { }\nfunc test() { owned ref empty a := new { }; }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = slot_address 1
    %2 = constant i64 0
    %3 = call_runtime allocate, %2 at 0:2
    %4 = constant address 0
    %5 = not_equal address %3, %4
    branch %5, block 1, block 2

  block 1:
    jump block 2

  block 2:
    %6 = constant i64 0
    store address %0, 0, %3
    store i64 %0, 8, %6
    %7 = slot_address 0
    %8 = load address %7, 0
    call_runtime free_block, %8 at 0:2
    return
)");
}

TEST(new_object_emitter, result_goes_to_the_caller) {
    expect_code("struct empty { }\nfunc test() -> owned ref empty { return new empty(); }", "test", R"(  block 0:
    %0 = constant i64 0
    %1 = call_runtime allocate, %0 at 0:2
    %2 = constant address 0
    %3 = not_equal address %1, %2
    branch %3, block 1, block 2

  block 1:
    jump block 2

  block 2:
    %4 = constant i64 0
    return %1, %4
)");
}

TEST(new_object_emitter, move_operator_does_the_same) {
    const emitted_source with_reference("struct point { i32 x; }\nfunc test() { owned ref point a := new { x = 1 }; }");
    const emitted_source with_move("struct point { i32 x; }\nfunc test() { owned ref point a <- new { x = 1 }; }");

    EXPECT_EQ(with_reference.describe("test"), with_move.describe("test"));
}

TEST(new_object_emitter, values_of_a_list_are_released_without_memory) {
    //the destructor is step 2, and does not run
    expect_code("struct point { } struct node { owned ref point p; destructor() { } }\nfunc test() { owned ref node a := new { p := null }; }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = slot_address 1
    %2 = offset_address %1, 0
    %3 = constant address 0
    %4 = constant i64 0
    store address %2, 0, %3
    store i64 %2, 8, %4
    %5 = constant i64 16
    %6 = call_runtime allocate, %5 at 0:2
    %7 = constant address 0
    %8 = slot_address 2
    %9 = equal address %6, %7
    store bool %8, 0, %9
    %10 = not_equal address %6, %7
    branch %10, block 1, block 2

  block 1:
    %11 = constant i64 16
    copy_memory %6, %1, %11
    jump block 2

  block 2:
    %12 = constant i64 16
    store address %0, 0, %6
    store i64 %0, 8, %12
    %13 = slot_address 2
    %14 = load bool %13, 0
    branch %14, block 3, block 4

  block 3:
    %15 = slot_address 1
    %16 = load address %15, 0
    call_runtime free_block, %16 at 0:2
    jump block 4

  block 4:
    %17 = slot_address 0
    %18 = load address %17, 0
    %19 = function_address 3
    %20 = constant i64 2
    call 4, %18, %19, %20 at 0:2
    return
)");
}

TEST(new_object_emitter, move_operator_in_a_list) {
    const emitted_source with_reference("struct node { owned ref node next; }\nfunc test() { owned ref node a := new { next := new node() }; }");
    const emitted_source with_move("struct node { owned ref node next; }\nfunc test() { owned ref node a := new { next <- new node() }; }");

    EXPECT_EQ(with_reference.describe("test"), with_move.describe("test"));
}

TEST(new_object_emitter, structs_with_an_owned_array_of_strings_are_not_supported_yet) {
    expect_not_supported("struct node { owned string[] items; } func test() { owned ref node a := new node(); }");
}

TEST(new_object_emitter, arguments_are_released_without_memory) {
    //the last argument first, and the number is not released
    expect_code("struct point { } struct file { destructor() { } } struct node { constructor(owned ref point p, i32 i, file f) { } }\nfunc test() {\nowned ref node a := new node(null, 1, { }); }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = constant address 0
    %2 = constant i64 0
    %3 = slot_address 2
    store address %3, 0, %1
    %4 = constant i32 1
    %5 = slot_address 3
    %6 = constant i64 0
    %7 = call_runtime allocate, %6 at 0:3
    %8 = constant address 0
    %9 = slot_address 1
    %10 = equal address %7, %8
    store bool %9, 0, %10
    %11 = not_equal address %7, %8
    branch %11, block 1, block 2

  block 1:
    call 1, %7, %1, %2, %4, %5 at 0:3
    jump block 2

  block 2:
    %12 = constant i64 0
    store address %0, 0, %7
    store i64 %0, 8, %12
    %13 = slot_address 1
    %14 = load bool %13, 0
    branch %14, block 3, block 4

  block 3:
    %15 = slot_address 3
    %16 = function_address 4
    %17 = constant i64 1
    call 5, %15, %16, %17 at 0:3
    %18 = slot_address 2
    %19 = load address %18, 0
    call_runtime free_block, %19 at 0:3
    jump block 4

  block 4:
    %20 = slot_address 0
    %21 = load address %20, 0
    call_runtime free_block, %21 at 0:3
    return
)");
}

TEST(new_object_emitter, objects_without_a_variable_are_released) {
    constexpr std::string_view source = "struct point { i32 x; func get() -> i32 { return x; } } func make() -> owned ref point { return new point(); } func look(ref point p) { } func test() { ";

    for (const auto *const statement : {
             "look(new point());",
             "look(make());",
             "make();",
             "i32 x = make().x;",
             "i32 x = make().get();",
             "bool b = make() :== null;",
             "point p = make();",
             "look(true ? new point() : null);"
         }) {
        const auto code = emitted_source(std::string(source) + statement + " }").describe_code("test");

        EXPECT_TRUE(code.contains("call_runtime free_block")) << code;
    }
}

TEST(new_object_emitter, functions_of_the_host) {
    const emitted_source source("struct point { i32 x; } @external_host\nfunc change(owned ref point p) -> owned ref point;");
    const std::vector registers = {shade::bytecode_type::address, shade::bytecode_type::i64};

    EXPECT_EQ(source.program.external_functions.front().signature, (shade::function_signature{.parameters = registers, .results = registers}));
}
