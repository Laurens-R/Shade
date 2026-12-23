//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <gtest/gtest.h>

#include "emitted_source.hpp"

TEST(loop_emitter, while_loop) {
    expect_statements("while (c()) { first(); } second();", R"(  block 0:
    jump block 1

  block 1:
    %0 = call 0 at 0:2
    branch %0, block 2, block 3

  block 2:
    call 1 at 0:2
    jump block 1

  block 3:
    call 2 at 0:2
    return
)");
}

TEST(loop_emitter, empty_while_loop) {
    expect_statements("while (c()) { }", R"(  block 0:
    jump block 1

  block 1:
    %0 = call 0 at 0:2
    branch %0, block 2, block 3

  block 2:
    jump block 1

  block 3:
    return
)");
}

TEST(loop_emitter, while_true_has_no_end_without_a_break) {
    expect_statements("while (true) { first(); } second();", R"(  block 0:
    jump block 1

  block 1:
    jump block 2

  block 2:
    call 1 at 0:2
    jump block 1
)");

    expect_statements("while (true) { if (c()) { return; } }", R"(  block 0:
    jump block 1

  block 1:
    jump block 2

  block 2:
    %0 = call 0 at 0:2
    branch %0, block 3, block 4

  block 3:
    return

  block 4:
    jump block 1
)");
}

TEST(loop_emitter, while_true_in_a_function_with_a_return_type) {
    expect_code("func test() -> i32 { while (true) { } }", "test", R"(  block 0:
    jump block 1

  block 1:
    jump block 2

  block 2:
    jump block 1
)");

    expect_code("func test() -> i32 { while (true) { return 1; break; } }", "test", R"(  block 0:
    jump block 1

  block 1:
    jump block 2

  block 2:
    %0 = constant i32 1
    return %0
)");
}

TEST(loop_emitter, first_break_makes_the_end_of_while_true) {
    expect_statements("while (true) { if (c()) { break; } first(); } second();", R"(  block 0:
    jump block 1

  block 1:
    jump block 2

  block 2:
    %0 = call 0 at 0:2
    branch %0, block 3, block 4

  block 3:
    jump block 5

  block 4:
    call 1 at 0:2
    jump block 1

  block 5:
    call 2 at 0:2
    return
)");

    expect_statements("while (true) { if (c()) { break; } break; } first();", R"(  block 0:
    jump block 1

  block 1:
    jump block 2

  block 2:
    %0 = call 0 at 0:2
    branch %0, block 3, block 4

  block 3:
    jump block 5

  block 4:
    jump block 5

  block 5:
    call 1 at 0:2
    return
)");
}

TEST(loop_emitter, no_other_constant_condition_is_special) {
    expect_statements("while (false) { first(); }", R"(  block 0:
    jump block 1

  block 1:
    %0 = constant bool false
    branch %0, block 2, block 3

  block 2:
    call 1 at 0:2
    jump block 1

  block 3:
    return
)");

    expect_statements("for (i32 i = 0; true; first()) { }", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i32 0
    store i32 %0, 0, %1
    jump block 1

  block 1:
    %2 = constant bool true
    branch %2, block 2, block 4

  block 2:
    jump block 3

  block 3:
    call 1 at 0:2
    jump block 1

  block 4:
    return
)");
}

TEST(loop_emitter, break_in_a_while_loop) {
    expect_statements("while (c()) { if (c()) { break; } first(); }", R"(  block 0:
    jump block 1

  block 1:
    %0 = call 0 at 0:2
    branch %0, block 2, block 3

  block 2:
    %1 = call 0 at 0:2
    branch %1, block 4, block 5

  block 3:
    return

  block 4:
    jump block 3

  block 5:
    call 1 at 0:2
    jump block 1
)");
}

TEST(loop_emitter, continue_in_a_while_loop) {
    expect_statements("while (c()) { if (c()) { continue; } first(); }", R"(  block 0:
    jump block 1

  block 1:
    %0 = call 0 at 0:2
    branch %0, block 2, block 3

  block 2:
    %1 = call 0 at 0:2
    branch %1, block 4, block 5

  block 3:
    return

  block 4:
    jump block 1

  block 5:
    call 1 at 0:2
    jump block 1
)");

    expect_statements("while (true) { continue; }", R"(  block 0:
    jump block 1

  block 1:
    jump block 2

  block 2:
    jump block 1
)");
}

TEST(loop_emitter, while_condition_with_blocks_of_its_own) {
    const auto code = emitted_source(create_source_with("while (c() && c()) { first(); } second();")).describe_code("test");

    //blocks 2 and 3 belong to the condition, and the next pass starts at its first block
    EXPECT_TRUE(code.contains(", block 4, block 5\n\n  block 4:\n    call 1 at 0:2\n    jump block 1\n\n  block 5:\n    call 2 at 0:2\n    return\n")) << code;
}

TEST(loop_emitter, for_loop) {
    expect_statements("for (i32 i = 0; i < 3; ++i) { first(); } second();", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i32 0
    store i32 %0, 0, %1
    jump block 1

  block 1:
    %2 = slot_address 0
    %3 = load i32 %2, 0
    %4 = constant i32 3
    %5 = less_signed i32 %3, %4
    branch %5, block 2, block 4

  block 2:
    call 1 at 0:2
    jump block 3

  block 3:
    %6 = slot_address 0
    %7 = load i32 %6, 0
    %8 = constant i32 1
    %9 = add i32 %7, %8
    store i32 %6, 0, %9
    jump block 1

  block 4:
    call 2 at 0:2
    return
)");
}

TEST(loop_emitter, for_loop_with_assignments) {
    expect_statements("i32 i = 0; for (i = 1; c(); i += 2) { }", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i32 0
    store i32 %0, 0, %1
    %2 = slot_address 0
    %3 = constant i32 1
    store i32 %2, 0, %3
    jump block 1

  block 1:
    %4 = call 0 at 0:2
    branch %4, block 2, block 4

  block 2:
    jump block 3

  block 3:
    %5 = slot_address 0
    %6 = load i32 %5, 0
    %7 = constant i32 2
    %8 = add i32 %6, %7
    store i32 %5, 0, %8
    jump block 1

  block 4:
    return
)");
}

TEST(loop_emitter, break_and_continue_in_a_for_loop) {
    expect_statements("for (i32 i = 0; c(); second()) { if (c()) { continue; } if (c()) { break; } first(); }", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i32 0
    store i32 %0, 0, %1
    jump block 1

  block 1:
    %2 = call 0 at 0:2
    branch %2, block 2, block 4

  block 2:
    %3 = call 0 at 0:2
    branch %3, block 5, block 6

  block 3:
    call 2 at 0:2
    jump block 1

  block 4:
    return

  block 5:
    jump block 3

  block 6:
    %4 = call 0 at 0:2
    branch %4, block 7, block 8

  block 7:
    jump block 4

  block 8:
    call 1 at 0:2
    jump block 3
)");
}

TEST(loop_emitter, update_is_emitted_if_the_body_never_reaches_it) {
    expect_statements("for (i32 i = 0; c(); first()) { break; }", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i32 0
    store i32 %0, 0, %1
    jump block 1

  block 1:
    %2 = call 0 at 0:2
    branch %2, block 2, block 4

  block 2:
    jump block 4

  block 3:
    call 1 at 0:2
    jump block 1

  block 4:
    return
)");
}

TEST(loop_emitter, statements_after_a_break_or_continue_are_not_emitted) {
    expect_statements("while (c()) { break; first(); }", R"(  block 0:
    jump block 1

  block 1:
    %0 = call 0 at 0:2
    branch %0, block 2, block 3

  block 2:
    jump block 3

  block 3:
    return
)");

    expect_statements("while (c()) { continue; first(); }", R"(  block 0:
    jump block 1

  block 1:
    %0 = call 0 at 0:2
    branch %0, block 2, block 3

  block 2:
    jump block 1

  block 3:
    return
)");
}

TEST(loop_emitter, variable_in_a_body_gets_its_value_in_each_pass) {
    expect_statements("while (c()) { i32 a = 1; }", R"(  block 0:
    jump block 1

  block 1:
    %0 = call 0 at 0:2
    branch %0, block 2, block 3

  block 2:
    %1 = slot_address 0
    %2 = constant i32 1
    store i32 %1, 0, %2
    jump block 1

  block 3:
    return
)");
}

TEST(loop_emitter, break_leaves_the_innermost_loop) {
    expect_statements("while (c()) { while (c()) { break; } first(); }", R"(  block 0:
    jump block 1

  block 1:
    %0 = call 0 at 0:2
    branch %0, block 2, block 3

  block 2:
    jump block 4

  block 3:
    return

  block 4:
    %1 = call 0 at 0:2
    branch %1, block 5, block 6

  block 5:
    jump block 6

  block 6:
    call 1 at 0:2
    jump block 1
)");

    expect_statements("while (true) { while (true) { while (true) { break; } break; } break; } first();", R"(  block 0:
    jump block 1

  block 1:
    jump block 2

  block 2:
    jump block 3

  block 3:
    jump block 4

  block 4:
    jump block 5

  block 5:
    jump block 6

  block 6:
    jump block 7

  block 7:
    jump block 8

  block 8:
    jump block 9

  block 9:
    call 1 at 0:2
    return
)");
}

TEST(loop_emitter, continue_belongs_to_the_innermost_loop) {
    expect_statements("while (true) { for (i32 i = 0; c(); first()) { continue; } }", R"(  block 0:
    jump block 1

  block 1:
    jump block 2

  block 2:
    %0 = slot_address 0
    %1 = constant i32 0
    store i32 %0, 0, %1
    jump block 3

  block 3:
    %2 = call 0 at 0:2
    branch %2, block 4, block 6

  block 4:
    jump block 5

  block 5:
    call 1 at 0:2
    jump block 3

  block 6:
    jump block 1
)");
}

TEST(loop_emitter, loop_without_an_end_in_a_loop) {
    expect_statements("while (c()) { while (true) { } first(); }", R"(  block 0:
    jump block 1

  block 1:
    %0 = call 0 at 0:2
    branch %0, block 2, block 3

  block 2:
    jump block 4

  block 3:
    return

  block 4:
    jump block 5

  block 5:
    jump block 4
)");
}

TEST(loop_emitter, loops_in_an_if) {
    expect_statements("if (c()) { while (c()) { first(); } } else { while (true) { } } second();", R"(  block 0:
    %0 = call 0 at 0:2
    branch %0, block 1, block 2

  block 1:
    jump block 3

  block 2:
    jump block 7

  block 3:
    %1 = call 0 at 0:2
    branch %1, block 4, block 5

  block 4:
    call 1 at 0:2
    jump block 3

  block 5:
    jump block 6

  block 6:
    call 2 at 0:2
    return

  block 7:
    jump block 8

  block 8:
    jump block 7
)");

    expect_statements("if (c()) { while (true) { } } else { return; } first();", R"(  block 0:
    %0 = call 0 at 0:2
    branch %0, block 1, block 2

  block 1:
    jump block 3

  block 2:
    return

  block 3:
    jump block 4

  block 4:
    jump block 3
)");
}

TEST(loop_emitter, if_without_an_end_in_a_loop) {
    expect_statements("while (c()) { if (c()) { break; } else { continue; } first(); }", R"(  block 0:
    jump block 1

  block 1:
    %0 = call 0 at 0:2
    branch %0, block 2, block 3

  block 2:
    %1 = call 0 at 0:2
    branch %1, block 4, block 5

  block 3:
    return

  block 4:
    jump block 3

  block 5:
    jump block 1
)");
}

TEST(loop_emitter, loop_as_a_module_statement) {
    expect_code("for (i32 i = 0; i < 2; ++i) { } func main() { }", "", R"(  block 0:
    %0 = slot_address 0
    %1 = constant i32 0
    store i32 %0, 0, %1
    jump block 1

  block 1:
    %2 = slot_address 0
    %3 = load i32 %2, 0
    %4 = constant i32 2
    %5 = less_signed i32 %3, %4
    branch %5, block 2, block 4

  block 2:
    jump block 3

  block 3:
    %6 = slot_address 0
    %7 = load i32 %6, 0
    %8 = constant i32 1
    %9 = add i32 %7, %8
    store i32 %6, 0, %9
    jump block 1

  block 4:
    call 0 at 0:0
    return
)");
}
