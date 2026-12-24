//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <algorithm>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "emitted_source.hpp"

namespace {
    constexpr std::string_view types = "struct point { } struct file { constructor(i32 i) { } destructor() { } } struct list { owned ref point p; }\n";

    /// The number of times that the function `test` writes to a `bool`. Every flag is written at least once.
    size_t count_flag_changes(const std::string_view function) {
        const auto code = emitted_source(std::string(types) + std::string(function)).describe_code("test");
        size_t count = 0;

        for (auto position = code.find("store bool"); position != std::string::npos; position = code.find("store bool", position + 1)) {
            ++count;
        }

        return count;
    }
}

TEST(variable_flags, moved_variable) {
    expect_code("struct file { destructor() { } }\nfunc test() {\nfile a;\nfile b <- a; }", "test", R"(  block 0:
    %0 = slot_address 0
    %1 = slot_address 1
    %2 = constant bool true
    store bool %1, 0, %2
    %3 = slot_address 2
    %4 = slot_address 0
    %5 = slot_address 1
    %6 = constant bool false
    store bool %5, 0, %6
    %7 = slot_address 2
    %8 = function_address 3
    %9 = constant i64 1
    call 4, %7, %8, %9 at 0:4
    %10 = slot_address 1
    %11 = load bool %10, 0
    branch %11, block 1, block 2

  block 1:
    %12 = slot_address 0
    %13 = function_address 3
    %14 = constant i64 1
    call 4, %12, %13, %14 at 0:3
    jump block 2

  block 2:
    return
)");
}

TEST(variable_flags, only_for_a_variable_that_is_moved) {
    EXPECT_EQ(count_flag_changes("func test() { file a = file(1); a = file(2); list b; b.p := null; }"), 0);
    EXPECT_EQ(count_flag_changes("func test() { file a = file(1); file b <- a; }"), 2);
    EXPECT_EQ(count_flag_changes("func test() { list a; list b <- a; a = { p := null }; }"), 3);
    EXPECT_EQ(count_flag_changes("func test() { file[2] a = { file(1), file(2) }; file[2] b <- a; }"), 2);
    //a parameter, and moves in every place
    EXPECT_EQ(count_flag_changes("func take(file f) { } func test(file a) { take(<- a); }"), 2);
    EXPECT_EQ(count_flag_changes("func test(file a) -> file { return a; }"), 2);
    EXPECT_EQ(count_flag_changes("func test(file a, file b) -> file { return true ? a : b; }"), 4);
    EXPECT_EQ(count_flag_changes("struct whole { file f; } func test(file a) { whole b = { f <- a }; }"), 2);
    EXPECT_EQ(count_flag_changes("func test(file a) { file[1] b = { <- a }; }"), 2);
    EXPECT_EQ(count_flag_changes("func test(file a, file b) { a <- b; }"), 2);
}

TEST(variable_flags, not_for_an_owner_or_a_value_that_needs_no_release) {
    EXPECT_EQ(count_flag_changes("func test() { owned ref file a := new file(1); owned ref file b <- a; }"), 0);
    EXPECT_EQ(count_flag_changes("func test() { point a; point b <- a; i32 c; i32 d <- c; ref file e; ref file f <- e; }"), 0);
}

TEST(variable_flags, not_for_a_part_of_a_variable) {
    EXPECT_EQ(count_flag_changes("func test() { list a; owned ref point b <- a.p; list[2] c; list d <- c[0]; }"), 0);
}
