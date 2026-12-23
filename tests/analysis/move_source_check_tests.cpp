//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "analyzed_source.hpp"

static constexpr std::string_view constant_message = "This is `const`, or a part of something that is, so it cannot be moved.";

/// The statements are on the third line, after everything that they need. `file` has no zero value.
static void expect_statement_errors(const std::string_view statements, const std::string_view errors) {
    expect_analysis_errors(std::format("struct file {{ constructor(string path) {{ }} func read() {{ }} }} struct box {{ i32 x; ref file r; }} func use(file a) {{ }} func number(i32 a) {{ }} func look(ref file a) {{ }}\nfunc f(bool b, const i32 c, i32 i, const box o, box p, const ref i32 r, file s, ref file t) {{\n{} }}", statements), errors);
}

TEST(move_source_check, constant) {
    expect_statement_errors("i32 a <- c;", std::format("3:10 {}\n", constant_message));
    expect_statement_errors("i32 a <- o.x;", std::format("3:12 {}\n", constant_message));
    expect_statement_errors("const ref i32 a <- r;", std::format("3:20 {}\n", constant_message));
    expect_statement_errors("i32 a <- b ? i : c;", std::format("3:18 {}\n", constant_message));
    expect_statement_errors("number(<- c);", std::format("3:11 {}\n", constant_message));
    expect_statement_errors("i32[1] a = { <- c };", std::format("3:17 {}\n", constant_message));
    //what the reference in the constant refers to is not moved, but the reference is
    expect_statement_errors("ref file a <- o.r;", "");
    expect_statement_errors("i32 a = c; i32 d <- i; i32 e <- c + 1; const i32 g <- p.x;", "");
}

TEST(move_source_check, different_kinds) {
    expect_statement_errors("use(<- t);", "3:8 A value of the type `ref file` cannot be moved to `file`. Both must be a plain value, a `ref`, a `ptr` or an `owned ref`.\n");
    expect_statement_errors("look(<- s);", "3:9 A value of the type `file` cannot be moved to `ref file`. Both must be a plain value, a `ref`, a `ptr` or an `owned ref`.\n");
    expect_statement_errors("use(<- s); look(<- t);", "");
}

static constexpr std::string_view zero_value_message = "Other code can still use this value after it is moved, and the type `file` has no zero value to leave behind.";

TEST(move_source_check, part_without_a_zero_value) {
    constexpr std::string_view types = "struct file { constructor(string path) { } } struct pair { file a; file b; constructor() { a = file(\"\"); b = file(\"\"); } func take() { file x <- a; } }\n";
    expect_analysis_errors(std::format("{}func f() {{ }}", types), std::format("1:146 {}\n", zero_value_message));

    constexpr std::string_view valid_types = "struct file { constructor(string path) { } } struct pair { file a; i32 n; constructor() { a = file(\"\"); } }\n";
    expect_analysis_errors(std::format("{}func f(pair p) {{ file x <- p.a; }}", valid_types), std::format("2:30 {}\n", zero_value_message));
    expect_analysis_errors(std::format("{}func f(file[] p) {{ file x <- p[0]; }}", valid_types), std::format("2:31 {}\n", zero_value_message));
    expect_analysis_errors(std::format("{}func f(pair p, file q, i32[] a) {{ i32 x <- p.n; i32 y <- a[0]; file z <- q; }}", valid_types), "");
}

TEST(move_source_check, variable_of_a_module) {
    constexpr std::string_view types = "struct file { constructor(string path) { } func read() { } } file a = file(\"\"); i32 n = 1;\n";
    expect_analysis_errors(std::format("{}func f() {{ file x <- a; }}", types), std::format("2:22 {}\n", zero_value_message));
    expect_analysis_errors(std::format("{}func f() {{ i32 x <- n; }}", types), "");
    //only an error if a function can reach it
    expect_analysis_errors(std::format("{}file x <- a;", types), "");
    expect_analysis_errors(std::format("{}file x <- a; func f() {{ a.read(); }}", types), std::format("2:11 {}\n", zero_value_message));
    expect_analysis_errors(std::format("{}i32 x <- n; func f() -> i32 {{ return n; }}", types), "");
    expect_analysis_errors(std::format("{}ref func() g := () {{ a.read(); }}; file x <- a;", types), std::format("2:45 {}\n", zero_value_message));
}

TEST(move_source_check, module_variable_in_a_converted_value) {
    //the conversion is added before the move is reported
    expect_analysis_errors("struct file { constructor(string path) { } func read() { } } func take(file f) -> i32 { return 1; } file a = file(\"\");\ni64 x = take(<- a); func f() { a.read(); }", std::format("2:17 {}\n", zero_value_message));
}

TEST(move_source_check, variable_of_another_module) {
    expect_analysis_errors("struct file { constructor(string path) { } func read() { } }\nmodule m { file a = file(\"\"); func g() { a.read(); } }\nmodule n { file x <- m::a; }", std::format("3:22 {}\n", zero_value_message));
}

TEST(move_source_check, variable_of_a_lambda) {
    expect_statement_errors("ref func() g := () { s.read(); }; file x <- s;", std::format("3:45 {}\n", zero_value_message));
    //the lambda refers to the value, and not to the variable
    expect_statement_errors("ref func() g := () { t.read(); }; ref file x <- t;", "");
    expect_statement_errors("ref func() g := () { i = 2; }; i32 x <- i;", "");
    expect_statement_errors("ref func() g := () { t.read(); }; file x <- s;", "");
    //also if the move comes first, because the lambda can be from an earlier pass
    expect_statement_errors("while (b) { file x <- s; s = file(\"\"); ref func() g := () { s.read(); }; }", std::format("3:23 {}\n", zero_value_message));
}

TEST(move_source_check, captured_variable) {
    constexpr std::string_view types = "struct file { constructor(string path) { } } func number(i32 a) { } func use(file a) { } func look(ref i32 a) { }\n";
    expect_analysis_errors(std::format("{}func f(ref file a, i32 i, string s) {{ [i, s]() {{ i32 x <- i; string y <- s; }}(); () {{ ref file x <- a; }}(); }}", types), "");
    expect_analysis_errors(std::format("{}func f(i32 i) {{ () {{ number(<- i); }}(); }}", types), "");
    expect_analysis_errors(std::format("{}func f(file a) {{ () {{ use(<- a); }}(); }}", types), std::format("2:30 {}\n", zero_value_message));
    //the variable is not a reference in the source, so it is not one in the lambda
    expect_analysis_errors(std::format("{}func f(i32 i) {{ () {{ look(<- i); }}(); }}", types), "2:30 A value of the type `i32` cannot be moved to `ref i32`. Both must be a plain value, a `ref`, a `ptr` or an `owned ref`.\n");
}

TEST(move_source_check, examples_of_the_specification) {
    constexpr std::string_view types = "struct node { i32 value; owned ref node next; constructor(i32 v) { value = v; } } struct p { i32 x; }\n";
    expect_analysis_errors(std::format("{}func make() -> owned ref node {{ return new node(1); }} func f(owned ref node[] items, node n, p q, u64 i) {{ owned ref node a <- items[i]; owned ref node b <- n.next; i32 c <- q.x; i32 d <- 5; i32 e <- d + 1; owned ref node g <- make(); }}", types), "");
    expect_analysis_errors(std::format("{}owned ref node first := new node(1); func take() -> owned ref node {{ owned ref node n <- first; return n; }} owned ref node a <- first; owned ref node second := new node(2); func show() {{ if (second :== null) {{ return; }} i32 v = second.value; }} owned ref node b <- second; show();", types), "");
}

TEST(move_source_check, variable_in_a_block_of_a_module) {
    constexpr std::string_view start = "struct file { constructor(string path) { } func read() { } }\n";
    expect_analysis_errors(std::format("{}if (true) {{ file a = file(\"\"); ref func() g := () {{ a.read(); }}; file b <- a; }}", start), std::format("2:76 {}\n", zero_value_message));
    expect_analysis_errors(std::format("{}if (true) {{ file a = file(\"\"); file b <- a; }}", start), "");
}

TEST(move_source_check, generic_code) {
    constexpr std::string_view types = "struct file { constructor(string path) { } } struct box<T> { T value; constructor(T v) { value <- v; } func take() -> T { T x <- value; return x; } }\n";
    expect_analysis_errors(std::format("{}func f(box<i32> b) {{ b.take(); }}", types), "");
    expect_analysis_errors(std::format("{}func f(box<file> b) {{ b.take(); }}", types), std::format("2:25 `box<file>::take` cannot be used: {} (1:130).\n", zero_value_message.substr(0, zero_value_message.size() - 1)));
    expect_analysis_errors("func f<T>(const T a) { T b <- a; }\nfunc g() { f(1); f(\"\"); }", std::format("1:31 {}\n", constant_message));
}

TEST(move_source_check, damaged_source) {
    expect_no_crash_if_damaged("struct file { i32 x; } file a; file b <- a; func f(file c, bool d) { ref func() g := () { c.x = 1; }; file e <- d ? c : a; }");
}
