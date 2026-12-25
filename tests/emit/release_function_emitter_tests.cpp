//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_program.hpp>

#include "emitted_source.hpp"

TEST(release_function_emitter, object) {
    const emitted_source source("struct file { destructor() { } } func test(owned ref file a) { }");

    EXPECT_EQ(source.describe_code("release an object"), R"(  block 0 (%0: address, %1: address, %2: i64):
    %3 = call_runtime get_first_released at 0:0
    call_runtime add_released, %0, %1, %2 at 0:0
    jump block 1

  block 1:
    %4 = call_runtime take_step, %3 at 0:0
    %5 = constant address 0
    %6 = not_equal address %4, %5
    branch %6, block 2, block 3

  block 2:
    %7 = load address %4, 0
    %8 = load address %4, 8
    %9 = load i64 %4, 16
    call_address 0, %8, %7, %9 at 0:0
    jump block 1

  block 3:
    return
)");
}

TEST(release_function_emitter, value) {
    const emitted_source source("struct file { destructor() { } } func test(file a) { }");

    EXPECT_EQ(source.describe_code("release a value"), R"(  block 0 (%0: address, %1: address, %2: i64):
    %3 = call_runtime get_first_released at 0:0
    jump block 1(%2)

  block 1 (%4: i64):
    %5 = constant i64 0
    %6 = not_equal i64 %4, %5
    branch %6, block 2, block 3

  block 2:
    call_address 0, %1, %0, %4 at 0:0
    jump block 4

  block 3:
    return

  block 4:
    %7 = call_runtime take_step, %3 at 0:0
    %8 = constant address 0
    %9 = not_equal address %7, %8
    branch %9, block 5, block 6

  block 5:
    %10 = load address %7, 0
    %11 = load address %7, 8
    %12 = load i64 %7, 16
    call_address 0, %11, %10, %12 at 0:0
    jump block 4

  block 6:
    %13 = constant i64 1
    %14 = subtract i64 %4, %13
    jump block 1(%14)
)");
}

TEST(release_function_emitter, function_value) {
    const emitted_source source("func test(owned ref func() f) { }");

    EXPECT_EQ(source.describe_code("release a function value"), R"(  block 0 (%0: address):
    %1 = constant address 0
    %2 = not_equal address %0, %1
    branch %2, block 1, block 2

  block 1:
    %3 = load address %0, 0
    %4 = constant address 0
    %5 = not_equal address %3, %4
    branch %5, block 3, block 4

  block 2:
    return

  block 3:
    %6 = constant i64 1
    call 2, %0, %3, %6 at 0:0
    jump block 2

  block 4:
    call_runtime free_block, %0 at 0:0
    jump block 2
)");
}

TEST(release_function_emitter, function_for_function_values_is_only_made_if_it_is_used) {
    const emitted_source used("func test(owned ref func() f, owned ref func(i32) g) { }");
    ASSERT_TRUE(used.program.release_function_value_function.has_value());
    ASSERT_TRUE(used.program.release_object_function.has_value());
    EXPECT_EQ(used.program.functions[std::to_underlying(*used.program.release_function_value_function)].name, "release a function value");
    EXPECT_EQ(std::ranges::count(used.program.functions, "release a function value", &shade::bytecode_function::name), 1);

    //the step function of an array adds a lambda to the list itself
    const emitted_source in_an_array("private func test(owned ref func()[] a) { }");
    EXPECT_FALSE(in_an_array.program.release_function_value_function.has_value());

    //nothing here is for the host
    const emitted_source without_owner("private func test(ref func() f) { ref func() g := () { }; }");
    EXPECT_FALSE(without_owner.program.release_function_value_function.has_value());
    EXPECT_FALSE(without_owner.program.release_object_function.has_value());
}

TEST(release_function_emitter, functions_for_a_function_value_of_the_host) {
    //the host can own a lambda that Shade never releases itself
    const std::vector<std::string> sources = {
        "func test(ref func() f) { }",
        "func test() -> owned ref func() { return null; }",
        "func test(ref func()[2] f) { }",
        "@external_host\nfunc test(const ref func(i32)[] f);",
        "@external_host\nfunc test() -> ref func(ref func());",
        "struct s { ref func() f; }",
        "struct s { i32 x; constructor(ref func() f) { } }"
    };

    for (const auto &text : sources) {
        SCOPED_TRACE(text);
        const emitted_source source(text);
        EXPECT_TRUE(source.program.release_object_function.has_value());
        EXPECT_TRUE(source.program.release_function_value_function.has_value());
    }

    const emitted_source without_function("struct funcs { i32 x; } func test(funcs f) { }");
    EXPECT_FALSE(without_function.program.release_object_function.has_value());
}

TEST(release_function_emitter, functions_are_made_once_and_only_if_they_are_used) {
    const emitted_source both("struct file { destructor() { } } struct s { destructor() { } } func test(file a, file b, owned ref file c, owned ref s d) { }");
    //2 destructors, `test`, the start function, 2 release functions, 2 step functions and 2 functions for the zero value
    EXPECT_EQ(both.program.functions.size(), 10);
    EXPECT_EQ(both.program.signatures.size(), 1);

    const emitted_source none("struct point { } func test(owned ref point a) { }");
    //`test`, the start function and the function for the zero value
    EXPECT_EQ(none.program.functions.size(), 3);
    EXPECT_TRUE(none.program.signatures.empty());

    //the host cannot get a struct here, so only what the program uses itself is made
    const emitted_source object("func test(owned i32[][] a) { }");
    EXPECT_NE(object.describe_code("release an object"), "<no function>");
    EXPECT_EQ(object.describe_code("release a value"), "<no function>");
}
