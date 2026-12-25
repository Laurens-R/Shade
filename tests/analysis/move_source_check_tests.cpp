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
    expect_statement_errors("i32 a = c; i32 d <- i; i32 e <- c + 1; const i32 g <- p.x;", "");
}

TEST(move_source_check, reference_in_a_constant) {
    //the move changes the field itself, and not what it refers to
    expect_statement_errors("ref file a <- o.r;", std::format("3:17 {}\n", constant_message));
    expect_statement_errors("look(<- o.r);", std::format("3:11 {}\n", constant_message));
    expect_statement_errors("ref file a <- b ? o.r : p.r;", std::format("3:21 {}\n", constant_message));

    constexpr std::string_view types = "struct node { i32 v; owned ref node next := null; ref node other := null; } struct inner { owned i32[] d; } struct holder { owned ref node o; ref node r; ptr node p; owned i32[] d; i32[] e; inner i; owned ref node[2] list; const ref node k; } func take(owned ref node n) -> i32 { return 1; } func change(ref node n) { }\n";
    const auto expect_errors = [&](const std::string_view code, const std::string_view errors) { expect_analysis_errors(std::string(types) + std::string(code), errors); };
    const auto expect_constant = [&](const std::string_view parameters, const std::string_view statement, const std::string_view value) {
        const auto code = std::format("func f({}) {{ {} }}", parameters, statement);
        const auto token = value.find_last_of(".[");
        SCOPED_TRACE(code);
        expect_errors(code, std::format("2:{} {}\n", code.find(value) + (value[token] == '.' ? token + 2 : token + 1), constant_message));
    };

    for (const std::string_view parameter : {"const holder h", "const ref holder h", "const ptr holder h"}) {
        expect_constant(parameter, "owned ref node x <- h.o;", "h.o");
        expect_constant(parameter, "ref node x <- h.r;", "h.r");
        expect_constant(parameter, "ptr node x <- h.p;", "h.p");
        expect_constant(parameter, "owned i32[] x <- h.d;", "h.d");
        expect_constant(parameter, "i32[] x <- h.e;", "h.e");
        expect_constant(parameter, "owned i32[] x <- h.i.d;", "h.i.d");
        expect_constant(parameter, "take(<- h.o);", "h.o");
        expect_constant(parameter, "owned ref node x <- h.list[0];", "h.list[0]");
    }

    expect_constant("const holder[] s", "owned ref node x <- s[0].o;", "s[0].o");
    expect_constant("const holder[2] s", "ref node x <- s[1].r;", "s[1].r");
    //only the reference is a part of the constant, and not the object that it refers to
    expect_errors("func f(const ref holder h) { owned ref node x <- h.r.next; ref node y <- h.r.other; owned ref node z <- h.o.next; i32 v <- h.r.v; }", "");
    expect_errors("func f(const ref holder h) { h.r.next := new { v = 1 }; h.o.v = 2; change(h.o); ref node x := h.r; }", "");
    expect_errors("func f(holder h) { ref node x <- h.r; owned ref node y <- h.o; owned i32[] z <- h.d; }", "");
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

TEST(move_source_check, returned_variable_of_a_lambda) {
    constexpr std::string_view types = "struct file { constructor(string path) { } func read() { } } struct pair { file a; constructor() { a = file(\"\"); } } func take(ref func() f) { }\n";
    const auto expect_errors = [&](const std::string_view code, const std::string_view errors) { expect_analysis_errors(std::string(types) + std::string(code), errors); };
    const auto expect_error = [&](const std::string_view code) {
        SCOPED_TRACE(code);
        expect_errors(code, std::format("2:{} {}\n", code.rfind("return s") + 8, zero_value_message));
    };

    expect_error("func f(file s) -> file { ref func() g := () { s.read(); }; return s; }");
    expect_error("func f() -> file { file s = file(\"\"); take([ref s]() { s.read(); }); return s; }");
    expect_error("func f<T>(T x, file s) -> file { take(() { s.read(); }); return s; }");
    //the variable of a lambda, and a lambda in a lambda
    expect_error("func f() { ref func(file) -> file g := (file s) -> file { take(() { s.read(); }); return s; }; }");
    expect_error("func f(file s) -> file { take(() { take(() { s.read(); }); }); return s; }");
    //the lambda can be from an earlier pass
    expect_error("func f(file s) -> file { while (true) { take(() { s.read(); }); if (true) { return s; } } }");
    expect_errors("func f(bool b, file s, file t) -> file { take(() { s.read(); t.read(); }); return b ? s : t; }", std::format("2:87 {0}\n2:91 {0}\n", zero_value_message));
    expect_errors("func f(bool b, file s, file t) -> file { take(() { t.read(); }); return b ? s : b ? file(\"\") : t; }", std::format("2:96 {}\n", zero_value_message));
}

TEST(move_source_check, returned_variable_that_no_lambda_can_reach) {
    constexpr std::string_view types = "struct file { constructor(string path) { } func read() { } } struct pair { file a; constructor() { a = file(\"\"); } } func take(ref func() f) { }\n";
    const auto expect_valid = [&](const std::string_view code) { expect_analysis_errors(std::string(types) + std::string(code), ""); };

    expect_valid("func f(file s) -> file { return s; }");
    expect_valid("func f(file s) -> file { take([s]() { s.read(); }); return s; }");
    expect_valid("func f(file s, file t) -> file { take(() { t.read(); }); return s; }");
    expect_valid("func f(file s) -> u64 { return sizeof(() { s.read(); }); }");
    //a field, and a variable around the lambda, are copied
    expect_valid("func f(pair s) -> file { take(() { s.a.read(); }); return s.a; }");
    expect_valid("func f(file s) { ref func() -> file g := () -> file { return s; }; }");
    //the lambda refers to the value, and not to the variable
    expect_valid("func f(ref file s) -> ref file { take(() { s.read(); }); return s; }");
    expect_valid("func f(owned ref file s) -> owned ref file { take(() { s.read(); }); return s; }");
    expect_valid("func f(ref file s) -> file { take(() { s.read(); }); return s; }");
}

TEST(move_source_check, returned_generic_variable) {
    constexpr std::string_view types = "struct file { constructor(string path) { } } func take(ref func() f) { } func use<T>(ref T a) { }\nfunc f<T>(T s) -> T { take(() { use(s); }); return s; }\n";
    expect_analysis_errors(std::format("{}func g() {{ f(1); f(\"\"); }}", types), "");
    expect_analysis_errors(std::format("{}func g(file s) {{ f(<- s); }}", types), std::format("3:18 `f<file>` cannot be used: {} (2:52).\n", zero_value_message.substr(0, zero_value_message.size() - 1)));
}

TEST(move_source_check, captured_variable) {
    constexpr std::string_view types = "struct file { constructor(string path) { } } func number(i32 a) { } func use(file a) { } func look(ref i32 a) { }\n";
    expect_analysis_errors(std::format("{}func f(ref file a, i32 i, string s) {{ [i, s]() {{ i32 x <- i; string y <- s; }}(); () {{ ref file x <- a; }}(); }}", types), "");
    expect_analysis_errors(std::format("{}func f(i32 i) {{ () {{ number(<- i); }}(); }}", types), "");
    expect_analysis_errors(std::format("{}func f(file a) {{ () {{ use(<- a); }}(); }}", types), std::format("2:30 {}\n", zero_value_message));
    //every kind of target, also through a `? :`
    expect_analysis_errors(std::format("{}struct box {{ i32 x; }} func f(i32 i, string s, i32[2] a, bool b, string t) {{ () {{ i32 x <- i; string y <- b ? s : t; i32[2] c <- a; box d = {{ x <- i }}; i32[1] e = {{ <- i }}; }}(); }}", types), "");
    expect_analysis_errors(std::format("{}func f(i32 i) {{\n() {{ ref i32 x <- i; }}(); }}", types), "3:16 A value of the type `i32` cannot be moved to `ref i32`. Both must be a plain value, a `ref`, a `ptr` or an `owned ref`.\n");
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
    expect_no_crash_if_damaged("struct file { constructor(i32 x) { } } func f(file c, file e, bool d) -> file { ref func() g := [e]() { e; }; return d ? c : e; }");
}
