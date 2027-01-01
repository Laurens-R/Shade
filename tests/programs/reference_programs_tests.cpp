//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <gtest/gtest.h>

#include "run_source.hpp"

TEST(reference_programs, assignment_changes_the_value) {
    expect_exit_code_of_statements(R"(
i32 x = 1;
ref i32 r := x;
r = 5;
exit x;)", 5);
}

TEST(reference_programs, reference_assignment_changes_the_address) {
    expect_exit_code_of_statements(R"(
i32 x = 1;
i32 y = 2;
ref i32 r := x;
r := y;
r = 7;
exit x * 10 + y;)", 17);
}

TEST(reference_programs, reference_to_the_same_value) {
    expect_exit_code_of_statements(R"(
i32 x = 1;
ref i32 r := x;
ref i32 s := r;
s += 4;
r++;
exit x;)", 6);
}

TEST(reference_programs, assignment_between_references) {
    expect_exit_code_of_statements(R"(
i32 x = 1;
i32 y = 2;
ref i32 r := x;
ref i32 s := y;
r = s;
y = 9;
exit x;)", 2);
}

TEST(reference_programs, comparison_of_addresses) {
    expect_exit_code_of_statements(R"(
i32 x = 1;
i32 y = 1;
ref i32 r := x;
exit i32(r :== x) + i32(r :== y) * 2 + i32(r == y) * 4 + i32(x :== y) * 8 + i32(r !== y) * 16;)", 21);
}

TEST(reference_programs, null) {
    expect_exit_code_of_statements(R"(
ref i32 r := null;
ref i32 s;
i32 x = 3;
bool a = r :== null && s :== null;
r := x;
exit i32(a) + i32(r !== null) * 2;)", 3);
}

TEST(reference_programs, null_is_read) {
    expect_runtime_error(R"(
ref i32 r := null;
i32 x = r;)", "main.shade:3: A value that is null is used.");
}

TEST(reference_programs, null_is_written) {
    expect_runtime_error(R"(
ref i32 r := null;
r = 5;)", "main.shade:3: A value that is null is used.");
}

TEST(reference_programs, null_in_a_compound_assignment) {
    expect_runtime_error(R"(
ref i32 r := null;
r += 5;)", "main.shade:3: A value that is null is used.");
}

TEST(reference_programs, null_in_an_increment) {
    expect_runtime_error(R"(
ref i32 r := null;
r++;)", "main.shade:3: A value that is null is used.");
}

TEST(reference_programs, null_in_a_comparison) {
    expect_runtime_error(R"(
ref i32 r := null;
bool b = r == 5;)", "main.shade:3: A value that is null is used.");
}

TEST(reference_programs, null_as_an_argument_that_is_copied) {
    expect_runtime_error(R"(
func f(i32 n) { }
ref i32 r := null;
f(r);)", "main.shade:4: A value that is null is used.");
}

TEST(reference_programs, null_as_an_argument) {
    expect_exit_code(R"(
func f(ref i32 n) -> bool { return n :== null; }
ref i32 r := null;
exit i32(f(r)) + i32(f(null)) * 2;)", 3);
}

TEST(reference_programs, null_check_comes_before_the_value) {
    expect_runtime_error(R"(
func get() -> i32 {
    exit 9;
}
ref i32 r := null;
r = get();)", "main.shade:6: A value that is null is used.");
}

TEST(reference_programs, target_stays_the_same_during_the_value) {
    expect_exit_code(R"(
i32 x = 1;
i32 y = 2;
ref i32 r := x;
func change() -> i32 { r := y; return 8; }
r = change();
exit x * 10 + y;)", 82);
}

TEST(reference_programs, parameters) {
    expect_exit_code(R"(
func add(ref i32 total, i32 n) { total += n; }
i32 x = 1;
add(x, 4);
ref i32 r := x;
add(r, 5);
exit x;)", 10);
}

TEST(reference_programs, parameter_gets_another_address) {
    expect_exit_code(R"(
i32 other = 50;
func change(ref i32 n) { n := other; n = 60; }
i32 x = 1;
change(x);
exit x + other;)", 61);
}

TEST(reference_programs, result) {
    expect_exit_code(R"(
i32 x = 1;
i32 y = 2;
func largest(ref i32 a, ref i32 b) -> ref i32 { return a > b ? a : b; }
largest(x, y) = 9;
exit x * 10 + y + largest(x, y);)", 28);
}

TEST(reference_programs, result_is_not_used) {
    expect_exit_code(R"(
i32 x = 1;
func get() -> ref i32 { x++; return null; }
get();
exit x;)", 2);
}

TEST(reference_programs, result_is_null) {
    expect_runtime_error(R"(
func get() -> ref i32 { return null; }
i32 x = 1;
x = get();)", "main.shade:4: A value that is null is used.");
}

TEST(reference_programs, conditional_expression) {
    expect_exit_code_of_statements(R"(
i32 x = 1;
i32 y = 2;
ref i32 a := x;
ref i32 b := y;
bool c = false;
ref i32 r := c ? a : b;
r = 6;
exit x * 10 + y;)", 16);
}

TEST(reference_programs, conditional_expression_with_null) {
    expect_exit_code_of_statements(R"(
i32 x = 1;
bool c = true;
i64 a = 4096;
ref i32 r := c ? null : null;
ptr i32 p := c ? ptr(a) : null;
ptr i32 q := c ? null : ptr(a);
ptr i32 t := !c ? null : c ? null : null;
exit i32(r :== null) + i32(p !== null) * 2 + i32(q :== null) * 4 + i32(t :== (c ? null : null)) * 16;)", 23);
}

//see /docs/language/types/references.md#null: it only has a type if something around it determines one
TEST(reference_programs, conditional_expression_with_only_null_and_no_type) {
    for (const std::string_view statement : {
        "c ? null : null;", "var a = c ? null : null;", "if (c ? null : null) { }", "lengthof(c ? null : null);", "foreach (char x in c ? null : null) { }", "bool b = bool(c ? null : null);", "string s = string(c ? null : null);",
        "string s = \"a\" + (c ? null : null);", "string s = \"a\"; s += c ? null : null;", "ptr i32 p := ptr(c ? null : null);", "substring(c ? null : null, 0, 1);", "i32 n = c ? null : null;", "i32[2] a = c ? null : null;", "(c ? null : null) == (c ? null : null);", "bool b = !(c ? null : null);"
    }) {
        SCOPED_TRACE(statement);
        EXPECT_TRUE(describe_run("func main() { bool c = true; " + std::string(statement) + " }", true).starts_with("compile errors:"));
    }
}

TEST(reference_programs, constant_reference_to_a_temporary_value) {
    expect_exit_code_of_statements(R"(
i32 x = 4;
const ref i32 r := x + 1;
const ref i64 s := x;
const ref i32 t := 7;
x = 0;
exit r * 100 + i32(s) * 10 + t;)", 547);
}

TEST(reference_programs, bool_follows_the_value) {
    expect_exit_code_of_statements(R"(
i32 x = 0;
ref i32 r := x;
i32 result = 0;
if (r) { result = 1; }
x = 3;
if (r) { result += 2; }
exit result;)", 2);
}

TEST(reference_programs, pointer) {
    expect_exit_code_of_statements(R"(
i32 x = 1;
ptr i32 p := x;
p = 5;
p += 2;
ptr i32 q := p;
exit x * 10 + i32(p :== q) + i32(q :== x) * 2;)", 73);
}

TEST(reference_programs, pointer_to_bool) {
    expect_exit_code_of_statements(R"(
i32 x = 0;
ptr i32 p := x;
i32 result = 0;
if (p) { result = 1; }
p := null;
if (!p) { result += 2; }
exit result;)", 3);
}

TEST(reference_programs, raw_addresses) {
    expect_exit_code_of_statements(R"(
i64 a = 4096;
ptr i32 p := ptr(a + 8);
ptr i32 q := 4104;
ptr f64 r := ptr(a);
exit i32(p :== q) + i32(p :== ptr(a)) * 2 + i32(p :== 0x1008) * 4 + i32(r !== null) * 8;)", 13);
}

TEST(reference_programs, index_on_a_pointer) {
    expect_exit_code_of_statements(R"(
i32[4] a = { 10, 20, 30, 40 };
ptr i32 p := a[1];
i8 back = -1;
p[1] = 5;
exit p[0] + p[back] + a[2];)", 35);
}

TEST(reference_programs, pointer_to_a_pointer) {
    expect_exit_code_of_statements(R"(
i32 x = 1;
i32 y = 2;
ptr i32 n := x;
ptr ptr i32 p := n;
p[0] := y;
p[0] = 8;
ptr ptr i32 q := p;
exit x * 10 + y + i32(q :== p) * 100 + i32(p !== null) * 1000 + i32(n :== y) * 200;)", 1318);
}

TEST(reference_programs, pointer_to_a_pointer_as_a_parameter) {
    expect_exit_code(R"(
i32 x = 3;
func open(ptr ptr i32 result) { result[0] := x; }
ptr i32 p := null;
open(p);
exit p;)", 3);
}

TEST(reference_programs, pointer_as_a_result) {
    expect_exit_code(R"(
i32 x = 3;
func get() -> ptr i32 { ptr i32 p := x; return p; }
get() = 8;
exit x + get()[0];)", 16);
}

TEST(reference_programs, two_variables_have_different_addresses) {
    expect_exit_code_of_statements(R"(
i8 a = 1;
i8 b = 1;
exit i32(a :== b);)", 0);
}

TEST(reference_programs, condition_tests_the_address_of_a_pointer_to_bool) {
    expect_exit_code_of_statements(R"(
bool x = false;
bool t = true;
ptr bool p := x;
i32 n = 0;
if (p) { n = 1; }
if (p && t) { n += 2; }
bool value = p;
if (value) { n += 100; }
p := null;
if (!p) { n += 4; }
if (p || x) { n += 100; }
n += p ? 100 : 8;
while (p) { n += 100; break; }
exit n;)", 15);
}
