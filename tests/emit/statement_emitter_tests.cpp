//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <gtest/gtest.h>

#include "emitted_source.hpp"

TEST(statement_emitter, if_without_else) {
    expect_statements("if (c()) { first(); } second();", R"(  block 0:
    %0 = call 0 at 0:2
    branch %0, block 1, block 2

  block 1:
    call 1 at 0:2
    jump block 2

  block 2:
    call 2 at 0:2
    return
)");
}

TEST(statement_emitter, if_with_else) {
    expect_statements("if (c()) { first(); } else { second(); } third();", R"(  block 0:
    %0 = call 0 at 0:2
    branch %0, block 1, block 2

  block 1:
    call 1 at 0:2
    jump block 3

  block 2:
    call 2 at 0:2
    jump block 3

  block 3:
    call 3 at 0:2
    return
)");
}

TEST(statement_emitter, last_condition_goes_to_the_end_without_else) {
    expect_statements("if (c()) { first(); } else if (c()) { second(); } third();", R"(  block 0:
    %0 = call 0 at 0:2
    branch %0, block 1, block 2

  block 1:
    call 1 at 0:2
    jump block 3

  block 2:
    %1 = call 0 at 0:2
    branch %1, block 4, block 3

  block 3:
    call 3 at 0:2
    return

  block 4:
    call 2 at 0:2
    jump block 3
)");
}

TEST(statement_emitter, each_condition_goes_to_the_next_one) {
    expect_statements("if (c()) { first(); } else if (c()) { second(); } else if (c()) { third(); } else { first(); }", R"(  block 0:
    %0 = call 0 at 0:2
    branch %0, block 1, block 2

  block 1:
    call 1 at 0:2
    jump block 3

  block 2:
    %1 = call 0 at 0:2
    branch %1, block 4, block 5

  block 3:
    return

  block 4:
    call 2 at 0:2
    jump block 3

  block 5:
    %2 = call 0 at 0:2
    branch %2, block 6, block 7

  block 6:
    call 3 at 0:2
    jump block 3

  block 7:
    call 1 at 0:2
    jump block 3
)");
}

TEST(statement_emitter, empty_bodies_have_their_own_block) {
    expect_statements("if (c()) { }", R"(  block 0:
    %0 = call 0 at 0:2
    branch %0, block 1, block 2

  block 1:
    jump block 2

  block 2:
    return
)");

    expect_statements("if (c()) { } else { }", R"(  block 0:
    %0 = call 0 at 0:2
    branch %0, block 1, block 2

  block 1:
    jump block 3

  block 2:
    jump block 3

  block 3:
    return
)");
}

TEST(statement_emitter, condition_with_a_constant_is_not_optimized) {
    expect_statements("if (true) { first(); }", R"(  block 0:
    %0 = constant bool true
    branch %0, block 1, block 2

  block 1:
    call 1 at 0:2
    jump block 2

  block 2:
    return
)");
}

TEST(statement_emitter, condition_with_blocks_of_its_own) {
    const auto code = emitted_source(create_source_with("if (c() && c()) { first(); } second();")).describe_code("test");

    //blocks 1 and 2 belong to the condition
    EXPECT_TRUE(code.contains(", block 3, block 4\n\n  block 3:\n    call 1 at 0:2\n    jump block 4\n\n  block 4:\n    call 2 at 0:2\n    return\n")) << code;
}

TEST(statement_emitter, body_that_does_not_reach_the_end) {
    expect_statements("if (c()) { return; } first();", R"(  block 0:
    %0 = call 0 at 0:2
    branch %0, block 1, block 2

  block 1:
    return

  block 2:
    call 1 at 0:2
    return
)");

    expect_statements("if (c()) { return; } else { first(); } second();", R"(  block 0:
    %0 = call 0 at 0:2
    branch %0, block 1, block 2

  block 1:
    return

  block 2:
    call 1 at 0:2
    jump block 3

  block 3:
    call 2 at 0:2
    return
)");

    expect_statements("if (c()) { first(); } else { return; } second();", R"(  block 0:
    %0 = call 0 at 0:2
    branch %0, block 1, block 2

  block 1:
    call 1 at 0:2
    jump block 3

  block 2:
    return

  block 3:
    call 2 at 0:2
    return
)");

    expect_statements("if (c()) { return; } else if (c()) { return; } first();", R"(  block 0:
    %0 = call 0 at 0:2
    branch %0, block 1, block 2

  block 1:
    return

  block 2:
    %1 = call 0 at 0:2
    branch %1, block 3, block 4

  block 3:
    return

  block 4:
    call 1 at 0:2
    return
)");
}

TEST(statement_emitter, no_end_if_nothing_reaches_it) {
    expect_statements("if (c()) { return; } else { exit; } first();", R"(  block 0:
    %0 = call 0 at 0:2
    branch %0, block 1, block 2

  block 1:
    return

  block 2:
    %1 = constant i32 0
    exit %1
)");

    expect_statements("if (c()) { return; } else if (c()) { return; } else { return; } first();", R"(  block 0:
    %0 = call 0 at 0:2
    branch %0, block 1, block 2

  block 1:
    return

  block 2:
    %1 = call 0 at 0:2
    branch %1, block 3, block 4

  block 3:
    return

  block 4:
    return
)");
}

TEST(statement_emitter, no_end_in_a_function_with_a_return_type) {
    expect_code("func test(bool a) -> i32 { if (a) { return 1; } else { return 2; } }", "test", R"(  block 0 (%0: bool):
    %1 = slot_address 0
    store bool %1, 0, %0
    %2 = slot_address 0
    %3 = load bool %2, 0
    branch %3, block 1, block 2

  block 1:
    %4 = constant i32 1
    return %4

  block 2:
    %5 = constant i32 2
    return %5
)");
}

TEST(statement_emitter, if_in_an_if) {
    expect_statements("if (c()) { if (c()) { first(); } second(); } third();", R"(  block 0:
    %0 = call 0 at 0:2
    branch %0, block 1, block 2

  block 1:
    %1 = call 0 at 0:2
    branch %1, block 3, block 4

  block 2:
    call 3 at 0:2
    return

  block 3:
    call 1 at 0:2
    jump block 4

  block 4:
    call 2 at 0:2
    jump block 2
)");

    expect_statements("if (c()) { if (c()) { return; } else { return; } second(); } first();", R"(  block 0:
    %0 = call 0 at 0:2
    branch %0, block 1, block 2

  block 1:
    %1 = call 0 at 0:2
    branch %1, block 3, block 4

  block 2:
    call 1 at 0:2
    return

  block 3:
    return

  block 4:
    return
)");
}

TEST(statement_emitter, two_ifs_after_each_other) {
    expect_statements("if (c()) { first(); } if (c()) { second(); }", R"(  block 0:
    %0 = call 0 at 0:2
    branch %0, block 1, block 2

  block 1:
    call 1 at 0:2
    jump block 2

  block 2:
    %1 = call 0 at 0:2
    branch %1, block 3, block 4

  block 3:
    call 2 at 0:2
    jump block 4

  block 4:
    return
)");
}

TEST(statement_emitter, if_as_a_module_statement) {
    expect_code("bool a = true; if (a) { exit; }", "", R"(  block 0:
    %0 = variable_address 0
    %1 = constant bool true
    store bool %0, 0, %1
    %2 = variable_address 0
    %3 = load bool %2, 0
    branch %3, block 1, block 2

  block 1:
    %4 = constant i32 0
    exit %4

  block 2:
    return
)");
}

TEST(statement_emitter, return_without_a_value) {
    expect_statements("return;", R"(  block 0:
    return
)");
}

TEST(statement_emitter, return_with_a_value) {
    expect_code("func test(f64 a) -> f64 { return a; }", "test", R"(  block 0 (%0: f64):
    %1 = slot_address 0
    store f64 %1, 0, %0
    %2 = slot_address 0
    %3 = load f64 %2, 0
    return %3
)");

    expect_code("func test() -> bool { return true; }", "test", R"(  block 0:
    %0 = constant bool true
    return %0
)");
}

TEST(statement_emitter, returned_value_is_converted) {
    expect_code("func test(i16 a) -> i64 { return a; }", "test", R"(  block 0 (%0: i16):
    %1 = slot_address 0
    store i16 %1, 0, %0
    %2 = slot_address 0
    %3 = load i16 %2, 0
    %4 = extend_signed i64 %3
    return %4
)");

    expect_code("func test(u16 a) -> u64 { return a; }", "test", R"(  block 0 (%0: i16):
    %1 = slot_address 0
    store i16 %1, 0, %0
    %2 = slot_address 0
    %3 = load i16 %2, 0
    %4 = extend_unsigned i64 %3
    return %4
)");
}

TEST(statement_emitter, exit_without_a_code_gives_zero) {
    expect_statements("exit;", R"(  block 0:
    %0 = constant i32 0
    exit %0
)");
}

TEST(statement_emitter, exit_with_a_code) {
    expect_statements("exit 3;", R"(  block 0:
    %0 = constant i32 3
    exit %0
)");
}

TEST(statement_emitter, code_of_exit_is_converted) {
    expect_code("func test(i8 a) { exit a; }", "test", R"(  block 0 (%0: i8):
    %1 = slot_address 0
    store i8 %1, 0, %0
    %2 = slot_address 0
    %3 = load i8 %2, 0
    %4 = extend_signed i32 %3
    exit %4
)");
}

TEST(statement_emitter, exit_ends_a_function_with_a_return_type) {
    expect_code("func test() -> i64 { exit 1; }", "test", R"(  block 0:
    %0 = constant i32 1
    exit %0
)");
}

TEST(statement_emitter, exit_as_a_module_statement) {
    expect_code("exit 2; func main() { }", "", R"(  block 0:
    %0 = constant i32 2
    exit %0
)");
}

TEST(statement_emitter, statements_that_can_never_run_are_not_emitted) {
    expect_statements("return; first();", R"(  block 0:
    return
)");

    expect_statements("first(); exit 1; second(); return;", R"(  block 0:
    call 1 at 0:2
    %0 = constant i32 1
    exit %0
)");

    expect_statements("{ return; } first();", R"(  block 0:
    return
)");

    expect_statements("{ { return; } first(); } second();", R"(  block 0:
    return
)");
}

TEST(statement_emitter, blocks) {
    expect_statements("{ first(); { second(); } } third();", R"(  block 0:
    call 1 at 0:2
    call 2 at 0:2
    call 3 at 0:2
    return
)");

    expect_statements("{ } first();", R"(  block 0:
    call 1 at 0:2
    return
)");
}

TEST(statement_emitter, empty_statements) {
    expect_statements("; first(); ;", R"(  block 0:
    call 1 at 0:2
    return
)");

    expect_statements("{ }; if (c()) { }; first();", R"(  block 0:
    %0 = call 0 at 0:2
    branch %0, block 1, block 2

  block 1:
    jump block 2

  block 2:
    call 1 at 0:2
    return
)");
}

TEST(statement_emitter, variables_with_the_same_name_in_other_blocks) {
    EXPECT_EQ(emitted_source("func test() { { i32 a = 1; } { i64 a = 2; } }").describe("test"), R"(function 0 "test" ()
  slot 0: size 4, alignment 4
  slot 1: size 8, alignment 8

  block 0:
    %0 = slot_address 0
    %1 = constant i32 1
    store i32 %0, 0, %1
    %2 = slot_address 1
    %3 = constant i64 2
    store i64 %2, 0, %3
    return
)");
}
