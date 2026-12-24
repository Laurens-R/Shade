//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "run_source.hpp"

namespace {
    /// Every call of `step` adds its digit to `trace`, so that shows which calls were made and in which order.
    const std::string step = "i32 trace = 0;\nfunc step(i32 digit) -> i32 { trace = trace * 10 + digit; return digit; }\nfunc check(i32 digit, bool result) -> bool { trace = trace * 10 + digit; return result; }\n";
}

TEST(control_flow_programs, end_of_the_program) {
    expect_exit_code("", 0);
    expect_exit_code("func main() { }", 0);
    expect_exit_code_of_statements("i32 a = 5;", 0);
    expect_exit_code_of_statements("exit;", 0);
    expect_exit_code_of_statements("exit 7;", 7);
    expect_exit_code_of_statements("exit -1;", -1);
    expect_exit_code_of_statements("exit -2147483648;", -2147483647 - 1);
    expect_exit_code_of_statements("exit 2147483647;", 2147483647);
}

TEST(control_flow_programs, first_branch_with_a_true_condition) {
    for (const auto &[value, code] : std::vector<std::pair<std::string, int32_t>>{{"-5", 1}, {"0", 2}, {"5", 3}, {"50", 4}}) {
        expect_exit_code_of_statements("i32 x = " + value + R"(;
i32 result = 0;

if (x < 0) {
    result = 1;
} else if (x == 0) {
    result = 2;
} else if (x < 10) {
    result = 3;
} else {
    result = 4;
}

exit result;)", code);
    }
}

TEST(control_flow_programs, if_without_else) {
    expect_exit_code_of_statements("i32 x = 1; if (x == 1) { x = 5; } if (x == 1) { x = 6; } exit x;", 5);
    expect_exit_code_of_statements("i32 x = 1; if (x == 2) { x = 5; } else if (x == 3) { x = 6; } exit x;", 1);
}

TEST(control_flow_programs, condition_that_is_a_number) {
    expect_exit_code_of_statements("i32 count = 256; if (count) { exit 1; } exit 2;", 1);
    expect_exit_code_of_statements("i32 count = 0; if (count) { exit 1; } exit 2;", 2);
    expect_exit_code_of_statements("f64 x = 0.5; if (x) { exit 1; } exit 2;", 1);
    expect_exit_code_of_statements("i32 n = 5; i32 total = 0; while (n) { total += n; n--; } exit total;", 15);
    expect_exit_code_of_statements("i64 a = 4294967296; bool b = true; exit a && b;", 1);
    expect_exit_code_of_statements("i64 a = 4294967296; exit !a;", 0);
}

TEST(control_flow_programs, logical_operators) {
    for (const auto &[left, right] : std::vector<std::pair<bool, bool>>{{false, false}, {false, true}, {true, false}, {true, true}}) {
        const auto variables = "bool a = " + std::string(left ? "true" : "false") + "; bool b = " + (right ? "true" : "false") + "; ";
        expect_exit_code_of_statements(variables + "exit a && b;", left && right);
        expect_exit_code_of_statements(variables + "exit a || b;", left || right);
        expect_exit_code_of_statements(variables + "exit !a || !b;", !left || !right);
        expect_exit_code_of_statements(variables + "if (a && b) { exit 1; } else { exit 0; }", left && right);
        expect_exit_code_of_statements(variables + "if (a || b) { exit 1; } else { exit 0; }", left || right);
    }

    expect_exit_code_of_statements("bool a = true; bool b = false; exit a || b && b;", 1);
    expect_exit_code_of_statements("bool a = true; bool b = false; exit (a || b) && b;", 0);
}

TEST(control_flow_programs, right_operand_is_skipped) {
    expect_exit_code(step + "check(1, false) && check(2, true); exit trace;", 1);
    expect_exit_code(step + "check(1, true) && check(2, true); exit trace;", 12);
    expect_exit_code(step + "check(1, true) || check(2, true); exit trace;", 1);
    expect_exit_code(step + "check(1, false) || check(2, true); exit trace;", 12);
    expect_exit_code(step + "if (check(1, false) && check(2, true) || check(3, true) && check(4, false) || check(5, true)) { step(6); } exit trace;", 13456);
    expect_exit_code_of_statements("i32 a = 10; i32 b = 0; exit b != 0 && a / b > 1;", 0);
    expect_exit_code_of_statements("i32 a = 10; i32 b = 0; exit b == 0 || a / b > 1;", 1);
}

TEST(control_flow_programs, operands_are_evaluated_from_left_to_right) {
    expect_exit_code(step + "i32 result = step(1) + step(2) * step(3); exit trace * 100 + result;", 12307);
    expect_exit_code(step + "i32 result = step(9) - (step(4) - step(3)); exit trace * 100 + result;", 94308);
    expect_exit_code(step + "bool result = step(1) > step(2); exit trace * 10 + result;", 120);
    expect_exit_code(step + "bool result = step(2) >= step(1); exit trace * 10 + result;", 211);
    expect_exit_code(step + "i32 result = step(8) / step(4) % step(3); exit trace * 10 + result;", 8432);
}

TEST(control_flow_programs, operand_is_read_before_the_next_one_changes_it) {
    expect_exit_code_of_statements("i32 i = 5; i32 x = i + i++; exit x * 10 + i;", 106);
    expect_exit_code_of_statements("i32 i = 5; i32 x = i++ + i; exit x * 10 + i;", 116);
    expect_exit_code_of_statements("i32 i = 5; i32 x = i * 100 + ++i * 10 + i; exit x;", 566);
    expect_exit_code("i32 a = 1;\nfunc change() -> i32 { a = 100; return 5; }\nexit a + change();", 6);
    expect_exit_code("i32 a = 1;\nfunc change() -> i32 { a = 100; return 5; }\nexit change() + a;", 105);
}

TEST(control_flow_programs, compound_assignment_reads_the_target_first) {
    expect_exit_code("i32 a = 1;\nfunc change() -> i32 { a = 100; return 5; }\na += change();\nexit a;", 6);
    expect_exit_code("i32 a = 1;\nfunc change() -> i32 { a = 100; return 5; }\na = a + change();\nexit a;", 6);
}

TEST(control_flow_programs, conditional_expression) {
    expect_exit_code_of_statements("i32 a = 3; i32 b = 5; i32 largest = a > b ? a : b; exit largest;", 5);
    expect_exit_code_of_statements("bool c = false; exit c ? 1 : 2;", 2);
    expect_exit_code_of_statements("i32 a = 0; exit a < 0 ? 1 : a == 0 ? 2 : 3;", 2);
    expect_exit_code_of_statements("i32 a = 5; exit a < 0 ? 1 : a == 0 ? 2 : 3;", 3);
    expect_exit_code_of_statements("i32 a = 5; i32 b = 6; exit (a > b ? a : b) * 10 + (a < b ? a : b);", 65);
    //the branches become an `f64`, which is rounded afterwards
    expect_exit_code_of_statements("bool c = true; i32 a = 7; f64 b = 2.5; i32 x = c ? b : a; exit x;", 2);
    expect_exit_code_of_statements("bool c = true; i32 a = 7; f64 b = 2.5; exit (c ? a : b) / 2 == 3.5;", 1);
}

TEST(control_flow_programs, only_one_branch_of_a_conditional_expression_is_evaluated) {
    expect_exit_code(step + "i32 result = check(1, true) ? step(2) : step(3); exit trace * 10 + result;", 122);
    expect_exit_code(step + "i32 result = check(1, false) ? step(2) : step(3); exit trace * 10 + result;", 133);
    expect_exit_code_of_statements("i32 a = 10; i32 b = 0; exit b == 0 ? -1 : a / b;", -1);
}

TEST(control_flow_programs, while_loop) {
    expect_exit_code_of_statements("i32 i = 0; while (i < 10) { i++; } exit i;", 10);
    expect_exit_code_of_statements("i32 i = 0; while (i > 0) { i++; } exit i;", 0);
    expect_exit_code_of_statements("i32 i = 0; while (true) { i++; if (i == 7) { break; } } exit i;", 7);
    expect_exit_code_of_statements("i32 i = 0; while (true) { i++; if (i == 7) { exit i * 2; } }", 14);
    expect_exit_code_of_statements("i32 i = 0; i32 total = 0; while (i < 10) { i++; if (i % 2 == 0) { continue; } total += i; } exit total;", 25);
}

TEST(control_flow_programs, for_loop) {
    expect_exit_code_of_statements("i32 total = 0; for (i32 i = 0; i < 10; ++i) { total += i; } exit total;", 45);
    expect_exit_code_of_statements("i32 total = 0; for (i32 i = 10; i > 0; i -= 3) { total = total * 100 + i; } exit total;", 10070401);
    expect_exit_code_of_statements("i32 i = 5; for (i = 1; i < 100; i = i * 2) { } exit i;", 128);
    expect_exit_code_of_statements("i32 total = 0; for (i32 i = 0; i < 0; ++i) { total += 1; } exit total;", 0);
    expect_exit_code_of_statements("i32 total = 0; for (i32 i = 0; i < 3; ++i) { total += 1; } for (i32 i = 0; i < 4; ++i) { total += 10; } exit total;", 43);
    expect_exit_code_of_statements("i32 count = 0; for (u8 i = 250; i != 5; ++i) { count++; } exit count;", 11);
}

TEST(control_flow_programs, break_and_continue_in_a_for) {
    //the update is executed after a `continue`, but not after a `break`
    expect_exit_code_of_statements(R"(
i32 digits = 0;
i32 i = 0;
for (i = 0; i < 10; ++i) {
    if (i == 2) { continue; }
    if (i == 5) { break; }
    digits = digits * 10 + i;
}
exit digits * 10 + i;)", 1345);
}

TEST(control_flow_programs, order_of_the_parts_of_a_for) {
    expect_exit_code(step + "i32 i = 0; for (i = step(1); check(2, i < 3); i += step(1)) { step(3); } exit trace;", 12312312);
}

TEST(control_flow_programs, nested_loops) {
    //`break` and `continue` only affect the innermost loop
    expect_exit_code_of_statements(R"(
i32 count = 0;
i32 outer = 0;

for (i32 i = 0; i < 10; ++i) {
    if (i == 7) { break; }
    if (i % 2 == 1) { continue; }

    for (i32 j = 0; j < 10; ++j) {
        if (j == i) { break; }
        if (j == 1) { continue; }
        count += 1;
    }

    i32 k = 0;

    while (true) {
        k++;
        if (k < 3) { continue; }
        break;
    }

    outer += k;
}

exit outer * 100 + count;)", 1209);
}

TEST(control_flow_programs, variable_in_a_loop_starts_again_in_each_pass) {
    expect_exit_code_of_statements("i32 total = 0; for (i32 i = 0; i < 5; ++i) { i32 x; x += 1; total += x; } exit total;", 5);
    expect_exit_code_of_statements("i32 total = 0; for (i32 i = 0; i < 5; ++i) { i32 x = i; x *= 2; total += x; } exit total;", 20);
}

TEST(control_flow_programs, blocks) {
    expect_exit_code_of_statements("i32 total = 0; { i32 x = 5; total += x; } { i32 x = 6; total += x; } ;; exit total;", 11);
}

TEST(control_flow_programs, long_loop) {
    expect_exit_code_of_statements("i64 total = 0; for (i32 i = 0; i < 1000000; ++i) { total += i; } exit total == 499999500000;", 1);
}

TEST(control_flow_programs, exit_in_nested_loops) {
    expect_exit_code_of_statements("for (i32 i = 0; i < 10; ++i) { for (i32 j = 0; j < 10; ++j) { if (i * j == 42) { exit i * 10 + j; } } } exit 0;", 67);
}

TEST(control_flow_programs, many_variables_at_the_same_time) {
    std::string statements;
    std::string sum = "0";

    for (int32_t index = 1; index <= 60; ++index) {
        const auto number = std::to_string(index);
        statements += "i32 a" + number + " = " + number + "; f64 b" + number + " = " + number + ".5;\n";
        sum += " + a" + number + " * " + number;
    }

    statements += "f64 total = 0.0;\n";

    for (int32_t index = 1; index <= 60; ++index) {
        statements += "total += b" + std::to_string(index) + ";\n";
    }

    //60 * 61 * 121 / 6, and 60 * 61 / 2 + 60 / 2
    expect_exit_code_of_statements(statements + "exit " + sum + ";", 73810);
    expect_exit_code_of_statements(statements + "exit total;", 1860);
}
