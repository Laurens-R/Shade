//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_type.hpp>

#include "emitted_source.hpp"

TEST(release_emitter, object_without_steps) {
    expect_code("struct point { i32 x; }\nfunc test() {\nowned ref point a; }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i64 16
    clear_memory %0, %1
    %2 = slot_address 0
    %3 = load address %2, 0
    call_runtime free_block, %3 at 0:3
    return
)");
}

TEST(release_emitter, values_without_an_owner_are_not_released) {
    const auto code = emitted_source("struct point { i32 x; } func test(ref point a, ptr point b) { point c; ref point d := c; point[3] e; i32 f; }").describe_code("test");

    EXPECT_FALSE(code.contains("call_runtime"));
}

TEST(release_emitter, object_with_steps) {
    expect_code("struct node { owned ref node next; }\nfunc test() {\nowned ref node a; }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i64 16
    clear_memory %0, %1
    %2 = slot_address 0
    %3 = load address %2, 0
    %4 = function_address 2
    %5 = constant i64 1
    call 3, %3, %4, %5 at 0:3
    return
)");
}

TEST(release_emitter, value_without_a_block) {
    expect_code("struct file { destructor() { } }\nfunc test() {\nfile[3] a; }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = slot_address 0
    %2 = function_address 3
    %3 = constant i64 3
    call 4, %1, %2, %3 at 0:3
    return
)");
}

TEST(release_emitter, parameter_in_memory) {
    expect_code("struct file { destructor() { } }\nfunc test(file a) {\n}", "test", R"(  block 0 (%0: address):
    %1 = function_address 3
    %2 = constant i64 1
    call 4, %0, %1, %2 at 0:3
    return
)");
}

TEST(release_emitter, array_without_steps) {
    expect_code("func test(owned i32[] a) { }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = load i64 %3, 8
    call_runtime free_block, %4 at 0:1
    return
)");
}

TEST(release_emitter, array_with_steps) {
    //the number of steps is the length times the steps of an element
    expect_code("struct pair { owned i32[] a; owned i32[] b; }\nfunc test(owned pair[] a) {\n}", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = load i64 %3, 8
    %6 = function_address 2
    %7 = constant i64 2
    %8 = multiply i64 %5, %7
    call 3, %4, %6, %8 at 0:3
    return
)");
}

TEST(release_emitter, values_for_the_host) {
    //the host releases what it gets, so the caller only releases what it gets back
    const emitted_source source("struct file { destructor() { } } @external_host\nfunc change(file f) -> file;\nfunc test(file a) { change(<- a); }");

    EXPECT_EQ(source.program.external_functions.front().signature.parameters, std::vector(2, shade::bytecode_type::address));
    EXPECT_NE(source.describe_code("test").find("call_external 0"), std::string::npos);
}

TEST(release_emitter, functions_with_values_that_must_be_released_are_for_the_host) {
    const emitted_source source("struct file { destructor() { } } func a(file f) { } func b() -> file[2] { return { { }, { } }; } func c(ref file f) { } func d(const ref i32[2] f) { }");
    std::vector<std::string> functions;

    for (const auto &function : source.program.callable_functions) {
        functions.push_back(function.declaration.get_text() + " -> " + function.declaration.return_type);
    }

    EXPECT_EQ(functions, (std::vector<std::string>{"a(file) -> ", "b() -> file[2]", "c(ref file) -> ", "d(const ref i32[2]) -> "}));
}
