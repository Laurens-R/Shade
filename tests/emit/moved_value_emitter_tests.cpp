//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <string>
#include <string_view>
#include <utility>

#include <gtest/gtest.h>

#include "emitted_source.hpp"

TEST(moved_value_emitter, local_number_leaves_nothing_behind) {
    const emitted_source with_move("func test(i32 a) { i32 b <- a; }");
    const emitted_source with_copy("func test(i32 a) { i32 b = a; }");

    EXPECT_EQ(with_move.describe("test"), with_copy.describe("test"));
}

TEST(moved_value_emitter, new_value_is_the_same_as_without_a_move) {
    constexpr std::string_view types = "struct point { i32 x; } struct file { constructor(i32 i) { } destructor() { } } func make() -> file { return file(1); }\n";

    for (const auto &[declaration, value] : {std::pair("i32 a ", "5 + 6"), std::pair("point a ", "{ x = 1 }"), std::pair("file a ", "file(1)"), std::pair("file a ", "make()"), std::pair("i32[2] a ", "{ 1, 2 }")}) {
        SCOPED_TRACE(value);
        const auto function = std::string(types) + "func test() { " + declaration;
        EXPECT_EQ(emitted_source(function + "<- " + value + "; }").describe("test"), emitted_source(function + "= " + value + "; }").describe("test"));
    }
}

TEST(moved_value_emitter, field_gets_its_zero_value) {
    expect_code("struct s { i32 x; ref i32 r; }\nfunc test(ref s a) { i32 b <- a.x; ref i32 c <- a.r; }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 1
    %4 = slot_address 0
    %5 = load address %4, 0
    check_null %5 at 0:2
    %6 = offset_address %5, 0
    %7 = load i32 %6, 0
    %8 = constant i32 0
    store i32 %6, 0, %8
    store i32 %3, 0, %7
    %9 = slot_address 2
    %10 = slot_address 0
    %11 = load address %10, 0
    check_null %11 at 0:2
    %12 = offset_address %11, 8
    %13 = load address %12, 0
    %14 = constant i64 16
    clear_memory %12, %14
    %15 = constant i64 4
    store address %9, 0, %13
    store i64 %9, 8, %15
    return
)");
}

TEST(moved_value_emitter, owner_becomes_null) {
    expect_code("struct point { }\nfunc test(owned ref point a) -> owned ref point { return a; }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 0
    %4 = load address %3, 0
    %5 = constant address 0
    store address %3, 0, %5
    %6 = constant i64 0
    %7 = slot_address 0
    %8 = load address %7, 0
    call_runtime free_block, %8 at 0:2
    return %4, %6
)");
}

TEST(moved_value_emitter, zero_value_of_a_constructor) {
    expect_code("struct s { i32 x; constructor() { } }\nfunc test(s[2] a) {\ns b <-\na[1]; }", "test", R"(  block 0 (%0: address):
    %1 = slot_address 0
    %2 = constant i64 1
    %3 = constant i64 2
    check_bounds %2, %3 at 0:4
    %4 = element_address %0, %2, 4
    %5 = constant i64 4
    copy_memory %1, %4, %5
    call 0, %4 at 0:4
    return
)");
}

TEST(moved_value_emitter, only_an_automatic_conversion_moves_the_value_in_it) {
    const auto automatic = emitted_source("struct s { i32 x; } func test(ref s a) { i64 b <- a.x; }").describe_code("test");
    const auto written = emitted_source("struct s { i32 x; } func test(ref s a) { i64 b <- i64(a.x); }").describe_code("test");

    EXPECT_TRUE(automatic.contains("constant i32 0")) << automatic;
    EXPECT_FALSE(written.contains("constant i32 0")) << written;
}

TEST(moved_value_emitter, value_that_nobody_takes_over_is_released) {
    //C does not become the owner of the array
    const auto moved_to_c = emitted_source("struct file { destructor() { } } @external_c(library = \"a\")\nref func call(file[2] f);\nfunc test(file[2] a) {\ncall(<- a);\n}").describe_code("test");
    const auto unused_result = emitted_source("struct file { destructor() { } }\n\nfunc make(file a) -> file { return a; } func test(file a) {\nmake(<- a);\n}").describe_code("test");

    //`a` has a flag that is `false`, so only the value on line 4 is really released
    for (const auto &code : {moved_to_c, unused_result}) {
        const auto first_release = code.find("function_address");

        ASSERT_NE(first_release, std::string::npos) << code;
        EXPECT_LT(code.find("constant bool false"), first_release) << code;
        EXPECT_TRUE(code.substr(first_release).contains(" at 0:4\n")) << code;
        EXPECT_TRUE(code.substr(first_release).contains(" at 0:5\n")) << code;
    }
}

TEST(moved_value_emitter, returned_variable_that_a_lambda_refers_to) {
    //the value goes to the result, then the constructor makes the zero value, and only then everything is released
    const auto code = emitted_source("struct file { i32 x; constructor() { } constructor(i32 i) { } destructor() { } } func test(file a, file b) -> file {\nref func() f := () { a = file(1); };\nreturn\na; }").describe_code("test");
    const auto value = code.find("copy_memory");
    const auto zero_value = code.find(" at 0:4\n");
    const auto first_release = code.find(" at 0:4\n", zero_value + 1);
    ASSERT_NE(first_release, std::string::npos) << code;
    EXPECT_LT(value, zero_value) << code;
    EXPECT_LT(zero_value, first_release) << code;
    EXPECT_FALSE(code.contains("bool")) << code;
}

TEST(moved_value_emitter, returned_number_that_a_lambda_refers_to) {
    expect_code("func test(i32 a) -> i64 { ref func() f := () { a = 1; }; return a; }", "test", R"(  block 0 (%0: i32):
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
    %8 = slot_address 0
    %9 = load i32 %8, 0
    %10 = constant i32 0
    store i32 %8, 0, %10
    %11 = extend_signed i64 %9
    return %11
)");
}

TEST(moved_value_emitter, returned_variable_that_no_lambda_refers_to) {
    //the lambda has a copy, or refers to another variable, so only the lambda itself is added
    const auto without_lambda = emitted_source("func test(i32 a) -> i64 { return a; }").describe_code("test");
    EXPECT_FALSE(without_lambda.contains("constant")) << without_lambda;

    for (const std::string_view capture : {"[a]() { a = 1; }", "[ref b]() { b = 1; }", "[]() { }"}) {
        const auto code = emitted_source("func test(i32 a, i32 b) -> i64 { ref func() f := " + std::string(capture) + "; return a; }").describe_code("test");
        EXPECT_FALSE(code.contains("constant i32 0")) << code;
        const auto with_flag = emitted_source("struct file { constructor() { } destructor() { } } func test(file a, i32 b) -> file { ref func() f := " + (capture.contains("a") ? std::string("[b]() { b = 1; }") : std::string(capture)) + "; return a; }").describe_code("test");
        EXPECT_TRUE(with_flag.contains("constant bool false")) << with_flag;
    }
}

TEST(moved_value_emitter, owned_array) {
    expect_code("func test(owned i32[] a) {\nowned i32[] b <- a; }", "test", R"(  block 0 (%0: address, %1: i64):
    %2 = slot_address 0
    store address %2, 0, %0
    store i64 %2, 8, %1
    %3 = slot_address 1
    %4 = slot_address 0
    %5 = load address %4, 0
    %6 = load i64 %4, 8
    %7 = constant address 0
    store address %4, 0, %7
    store address %3, 0, %5
    store i64 %3, 8, %6
    %8 = slot_address 1
    %9 = load address %8, 0
    %10 = load i64 %8, 8
    call_runtime free_block, %9 at 0:2
    %11 = slot_address 0
    %12 = load address %11, 0
    %13 = load i64 %11, 8
    call_runtime free_block, %12 at 0:2
    return
)");
}
