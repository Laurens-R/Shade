//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstddef>
#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/meta/module_definition.hpp>

#include "analyzed_source.hpp"

namespace {
    constexpr std::string_view declarations = "struct node { i32 value; } func c() -> bool { return true; } func use(i32 x) { } func look(ref node n) { } func take(owned ref node n) -> i32 { return 1; }\n";

    std::string get_message(const std::string_view name) {
        return std::format("`{}` may have been moved, so it cannot be used until it gets a new value.\n", name);
    }

    std::string get_target_message(const std::string_view name) {
        return std::format("`{}` is used in the target of this assignment, so it cannot be moved in the value.\n", name);
    }

    /// Expects one error for each `$` in the body, which is left out of the source. It stands before the use of a variable with a name of one letter.
    void expect_moved(const std::string_view body) {
        constexpr std::string_view start = "func f(i32 a, i32 b, owned ref node n, owned ref node m, ref i32 r, i32[] s, ptr i32 p) { ";
        std::string code(start);
        std::string errors;

        for (size_t index = 0; index < body.size(); ++index) {
            if (body[index] == '$') {
                errors += std::format("2:{} {}", code.size() + 1, get_message(body.substr(index + 1, 1)));
            } else {
                code += body[index];
            }
        }

        expect_analysis_errors(std::string(declarations) + code + " }", errors);
    }
}

TEST(moved_variable_check, every_type_can_be_moved) {
    expect_moved("i32 x <- a; use($a);");
    expect_moved("owned ref node x <- n; look($n);");
    expect_moved("ref i32 x <- r; use($r);");
    expect_moved("i32[] x <- s; use($s[0]);");
    expect_moved("ptr i32 x <- p; use($p[0]);");
    expect_moved("i32 x = a; use(a); use(x);");
    expect_moved("i32 x = 1; i32 y <- x; use(y); use($x);");
}

TEST(moved_variable_check, new_value) {
    expect_moved("i32 x <- a; a = 1; use(a);");
    expect_moved("i32 x <- a; a <- b; use(a); use($b);");
    expect_moved("n <- m; look(n); m := new node(); look(m);");
    expect_moved("m <- n; n := new node(); look(n);");
    expect_moved("ref i32 x <- r; r := a; use(r);");
    expect_moved("i32[] x <- s; s := x; use(s[0]);");
}

TEST(moved_variable_check, value_behind_a_reference) {
    //only `:=` and `<-` give the reference itself a new value
    expect_moved("ref i32 x <- r; $r = 1; use(r);");
    expect_moved("ref i32 x <- r; $r += 1;");
    expect_moved("ref i32 x <- r; $r++;");
    expect_moved("ptr i32 x <- p; $p = 1;");
    expect_moved("i32[] x <- s; $s = { 1 };");
    expect_moved("m <- n; $n = node();");
}

TEST(moved_variable_check, changes_use_the_old_value) {
    expect_moved("i32 x <- a; $a += 1; use(a);");
    expect_moved("i32 x <- a; $a++; use(a);");
    expect_moved("i32 x <- a; i32 y = --$a;");
    expect_moved("a += 1; a++; use(a);");
}

TEST(moved_variable_check, parts_of_a_variable) {
    expect_moved("m <- n; $n.value = 1; n.value = 2;");
    expect_moved("i32[] x <- s; $s[0] = 1;");
    //a field or element gets its zero value
    expect_moved("i32 x <- n.value; use(n.value);");
    expect_moved("i32 x <- s[0]; use(s[0]);");
    expect_moved("s[b] <- a; use(b); use($a);");
    expect_moved("i32 x <- a; s[$a] = 1;");
}

TEST(moved_variable_check, values_that_do_not_move_a_variable) {
    expect_moved("i32 x <- a + b; use(a); use(b);");
    expect_moved("i32 x <- -a; use(a);");
    expect_moved("i32 x <- i32(a); use(a);");
    expect_moved("i32 x <- 5; i32 y <- take(new node()); use(x);");
}

TEST(moved_variable_check, conditional_expressions) {
    expect_moved("i32 x <- c() ? a : b; use($a); use($b);");
    expect_moved("i32 x <- c() ? a : (c() ? b : 1); use($a); use($b);");
    expect_moved("i32 x <- c() ? a + 1 : 2; use(a);");
    expect_moved("i32 x = c() ? take(<- n) : take(<- n); look($n);");
    expect_moved("i32 x <- a; i32 y = c() ? $a : b;");
}

TEST(moved_variable_check, arguments_and_lists) {
    expect_moved("take(<- n); look($n);");
    expect_moved("take(<- c() ? n : m); look($n); look($m);");
    expect_moved("i32 x = n.value + take(<- n) + $n.value;");
    expect_moved("a += take(<- n); n := new node(); look(n);");
    expect_moved("node x = { value <- a }; use($a);");
    expect_moved("node x = { value = a }; use(a);");
    expect_moved("owned i32[] x := { <- a, b }; use($a); use(b);");
}

TEST(moved_variable_check, target_that_is_a_reference_is_used_last) {
    expect_moved("$n = node { value = take(<- n) };");
    expect_moved("n := new node { value = take(<- n) }; look(n);");
}

TEST(moved_variable_check, move_of_a_variable_in_the_target) {
    const auto expect_target_error = [](const std::string_view body) {
        const auto marker = body.find('$');
        std::string code = "func f(i32 a, owned ref node n, owned ref node m, i32[] s) { ";
        const size_t column = code.size() + marker + 1;
        code += std::string(body.substr(0, marker)) + std::string(body.substr(marker + 1)) + " }";
        expect_analysis_errors(std::string(declarations) + code, std::format("2:{} {}", column, get_target_message(body.substr(marker + 1, 1))));
    };

    expect_target_error("n.value = take(<- $n);");
    expect_target_error("n.value += take(<- $n);");
    expect_target_error("n.value <- take(<- $n);");
    expect_target_error("n.value = c() ? take(<- $n) : 1;");
    expect_target_error("n.value = take(<- c() ? $n : m);");
    expect_target_error("s[a] <- $a;");
    //the move itself is the only problem
    expect_target_error("n.value = take(<- $n); look(n);");
    expect_target_error("while (c()) { n.value = take(<- $n); }");

    expect_moved("n.value = take(<- m); s[0] = n.value;");
    expect_moved("n.value = 1; a = take(<- n);");
    expect_moved("n.value = m.value; m.value = take(<- n);");
    expect_moved("i32[] x := s; s[take(<- n)] = take(<- m);");
}

TEST(moved_variable_check, move_of_a_variable_with_a_zero_value_in_the_target) {
    const std::string start(declarations);
    expect_analysis_errors(start + "owned ref node g := new node();\nfunc f() { g.value = take(<- g); }", "3:30 " + get_target_message("g"));
    expect_analysis_errors(start + "struct p { owned ref node g; func f() { this.g.value = take(<- g); } }", "2:64 " + get_target_message("g"));
    expect_analysis_errors(start + "struct p { owned ref node g; func f(ref p other) { other.g.value = take(<- g); } }", "");
    //what a lambda has captured
    expect_analysis_errors("func f(i32[] s, i32 a) { ref func() g := [s, a]() { s[a] <- a; }; }", "1:61 " + get_target_message("a"));
}

TEST(moved_variable_check, move_of_a_part_in_the_target) {
    constexpr std::string_view types = "struct node { i32 value; owned ref node next := null; i32[2] list = { 0, 0 }; inner part = { next := null }; } struct inner { owned ref node next; } func take(owned ref node n) -> i32 { return 1; } func take_struct(inner n) -> i32 { return 1; } func take_all(owned ref node[] n) -> i32 { return 1; } func pass(owned ref node n) -> owned ref node { return n; } func c() -> bool { return true; }\n";
    //the `$` stands before the name or bracket that is reported, and is left out of the source
    const auto expect_error = [&](const std::string_view body, const std::string_view name) {
        SCOPED_TRACE(body);
        const auto marker = body.find('$');
        const std::string start = "func f(ref node x, ref node y, owned ref node[] items, owned ref node[] others, i32 i) { ";
        expect_analysis_errors(std::format("{}{}{}{} }}", types, start, body.substr(0, marker), body.substr(marker + 1)), std::format("2:{} {}", start.size() + marker + 1, get_target_message(name)));
    };
    const auto expect_valid = [&](const std::string_view body) {
        SCOPED_TRACE(body);
        expect_analysis_errors(std::format("{}func f(ref node x, ref node y, owned ref node[] items, owned ref node[] others, i32 i) {{ {} }}", types, body), "");
    };

    expect_error("x.next.value = take(<- x.$next);", "x.next");
    expect_error("x.next.value += take(<- x.$next);", "x.next");
    expect_error("x.next.value <- take(<- x.$next);", "x.next");
    expect_error("x.next.next := new node { value = take(<- x.$next) };", "x.next");
    expect_error("x.next.next.value = take(<- x.$next);", "x.next");
    expect_error("x.next.next.value = take(<- x.next.$next);", "x.next.next");
    expect_error("x.next.value = c() ? take(<- x.$next) : 1;", "x.next");
    expect_error("x.next.value = take(<- c() ? x.$next : y.next);", "x.next");
    expect_error("x.part.next.value = take_struct(<- x.$part);", "x.part");
    expect_error("x.next.list[0] = take(<- x.$next);", "x.next");
    expect_error("items[0].value = take(<- items$[0]);", "items[0]");
    expect_error("items[1 + 1].value = take(<- items$[2]);", "items[2]");
    expect_error("items[0].next.value = take(<- items[0].$next);", "items[0].next");
    //the value of the object is stored after it was moved
    expect_error("x.next = node { value = take(<- x.$next) };", "x.next");
    expect_error("items[0] = node { value = take(<- items$[0]) };", "items[0]");

    //the target itself gets a new value
    expect_valid("x.next <- pass(<- x.next); x.next := new node { value = take(<- x.next) }; items[0] <- pass(<- items[0]);");
    expect_valid("x.next <- x.next.next; x.value <- x.value; items[0] <- items[1]; items[0] <- items[0];");
    //another object, or something that the compiler does not compare
    expect_valid("x.next.value = take(<- y.next); x.value = take(<- x.next); x.next.value = take(<- x.next.next); y.next.value = 1; x.value = take(<- y.next);");
    expect_valid("items[0].value = take(<- items[1]); items[i].value = take(<- items[0]); items[i].value = take(<- items[i]); items[0].value = take(<- others[0]);");
    expect_valid("x.next.value = 1; i32 a = take(<- x.next);");
}

TEST(moved_variable_check, move_of_a_field_or_module_variable_that_the_target_refers_to) {
    const std::string start(declarations);
    //such a variable has a zero value after the move, but the target was calculated before it
    expect_analysis_errors(start + "owned ref node g := new node();\nfunc f() { g = node { value = take(<- g) }; }", "3:39 " + get_target_message("g"));
    expect_analysis_errors(start + "struct p { owned ref node g; func f() { g = node { value = take(<- g) }; } }", "2:68 " + get_target_message("g"));
    expect_analysis_errors(start + "struct p { owned ref node g; func f() { this.g = node { value = take(<- g) }; } }", "2:73 " + get_target_message("g"));
    expect_analysis_errors(start + "struct p { owned ref node g; func f() { g := new node { value = take(<- g) }; } }", "");
}

TEST(moved_variable_check, moved_again) {
    expect_moved("i32 x <- a; i32 y <- $a; i32 z <- a;");
    expect_moved("a <- a; use(a);");
}

TEST(moved_variable_check, one_error_for_each_move) {
    expect_moved("i32 x <- a; use($a); use(a); a = 1; x <- a; use($a);");
}

TEST(moved_variable_check, branches) {
    expect_moved("if (c()) { m <- n; } look($n);");
    expect_moved("if (c()) { m <- n; } else { look(n); }");
    expect_moved("if (c()) { m <- n; n := new node(); } look(n);");
    expect_moved("if (c()) { m <- n; return; } look(n);");
    expect_moved("if (c()) { m <- n; exit; } look(n);");
    expect_moved("if (c()) { } else if (take(<- n) > 0) { } else { look($n); }");
    expect_moved("if (c()) { } else if (c()) { m <- n; } else { } look($n);");
    expect_moved("m <- n; if (c()) { n := new node(); } else { n := new node(); } look(n);");
    expect_moved("m <- n; if (c()) { n := new node(); } look($n);");
    expect_moved("bool x = c() && take(<- n) > 0; look($n);");
    expect_moved("bool x = take(<- n) > 0 || c(); look($n);");
    expect_moved("return; m <- n; look(n);");
}

TEST(moved_variable_check, loops) {
    expect_moved("while (c()) { look($n); m <- n; }");
    expect_moved("while (c()) { m <- $n; }");
    expect_moved("while (c()) { m <- n; break; }");
    expect_moved("while (c()) { m <- n; n := new node(); }");
    expect_moved("while (c()) { look($n); if (c()) { m <- n; continue; } }");
    expect_moved("while (c()) { m <- n; break; } look($n);");
    expect_moved("for (i32 i = 0; i < 2; i++) { m <- $n; }");
    expect_moved("for (i32 i = 0; i < 2; n := new node()) { m <- n; }");
    expect_moved("foreach (i32 x in s) { m <- $n; }");
    expect_moved("while (c()) { while (c()) { look($n); } m <- n; }");
    expect_moved("while (c()) { while (c()) { m <- $n; } }");
}

TEST(moved_variable_check, variables_of_a_loop_are_new_in_each_pass) {
    expect_moved("while (c()) { i32 x = 1; use(x); i32 y <- x; }");
    expect_moved("while (c()) { i32 x; use(x); i32 y <- x; }");
    expect_moved("foreach (i32 x in s) { use(x); i32 y <- x; }");
    expect_moved("foreach (i32 x in s) { i32 y <- x; use($x); }");
    //the variable in the header of a `for` is not
    expect_moved("for (i32 i = 0; c(); use(b)) { i32 y <- $i; }");
}

TEST(moved_variable_check, lambdas) {
    expect_moved("m <- n; ref func() g := () { look($n); };");
    expect_moved("i32 x <- a; ref func() g := [$a]() { use(a); };");
    expect_moved("ref func() g := () { look(n); }; m <- n; g();");
    //a captured variable gets its zero value
    expect_moved("ref func() g := [a]() { i32 x <- a; use(a); };");
    expect_moved("ref func(i32) g := (i32 x) { i32 y <- x; use($x); };");
    expect_moved("ref func(i32) g := (i32 x) { i32 y = x; i32 z <- y; use($y); };");
}

TEST(moved_variable_check, function_values) {
    expect_moved("ref func() g := () { }; ref func() h <- g; h(); $g();");
}

TEST(moved_variable_check, array_of_a_foreach) {
    //the length is read again before each pass
    expect_moved("foreach (i32 x in $s) { i32[] y <- s; }");
    expect_moved("i32[] z := s; foreach (i32 x in $s) { s := z; i32[] y <- s; }");
    expect_moved("foreach (i32 x in s) { i32[] y <- s; break; }");
    expect_moved("foreach (i32 x in s) { i32[] y <- s; s := y; }");
}

//see /docs/language/statements.md#characters-of-a-string
TEST(moved_variable_check, string_of_a_foreach) {
    //the loop goes through the text from the start, so the variable is only read once
    expect_moved("string t = \"a\"; foreach (char x in t) { t = \"b\"; string y <- t; }");
    expect_moved("string t = \"a\"; foreach (char x in t) { string y <- $t; }");
    expect_moved("string t = \"a\"; string y <- t; foreach (char x in $t) { }");
}

TEST(moved_variable_check, size_of_a_moved_variable) {
    expect_moved("i32 x <- a; u64 y = sizeof(a);");
}

TEST(moved_variable_check, fields_and_module_variables_in_a_function) {
    expect_analysis_errors("i32 g = 1; func f() { i32 x <- g; x = g; }", "");
    expect_analysis_errors("struct p { i32 a; func f() { i32 x <- a; x = a; x <- this.a; x = this.a; } }", "");
}

TEST(moved_variable_check, module_level_statements) {
    expect_analysis_errors("i32 a = 1;\ni32 b <- a;\nb = a;\na = 2;\nb = a;", "3:5 " + get_message("a"));
    expect_analysis_errors("i32 a = 1;\nif (a > 0) {\n    i32 x <- a;\n    x = x;\n    i32 y <- x;\n    y = x;\n}\na++;", "6:9 " + get_message("x") + "8:1 " + get_message("a"));
    expect_analysis_errors("i32 a = 1;\nwhile (true) {\n    i32 x <- a;\n}", "3:14 " + get_message("a"));
    //a function can still use the variable, and sees its zero value
    expect_analysis_errors("i32 a = 1;\ni32 b <- a;\nfunc f() -> i32 { return a; }", "");
}

TEST(moved_variable_check, module_level_return) {
    //the parser reports it, and the module is not analyzed
    const analyzed_source source("i32 a = 1; return; i32 b <- a; b = a;");
    EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
}

TEST(moved_variable_check, module_level_statements_of_several_modules) {
    analyzed_source source("i32 a = 1;\nmodule m {\n    i32 b <- a;\n    module n {\n        i32 c <- b;\n    }\n    i32 d = b;\n}\nmodule o {\n    i32 e = 1;\n}\nm::d = a;");
    EXPECT_EQ(source.describe_errors(), "7:13 " + get_message("b") + "12:8 " + get_message("a"));
    EXPECT_TRUE(source.get_module("")->has_errors);
    EXPECT_TRUE(source.get_module("m")->has_errors);
    EXPECT_FALSE(source.get_module("m::n")->has_errors);
    EXPECT_FALSE(source.get_module("o")->has_errors);
}

TEST(moved_variable_check, generic_code) {
    //an error that does not depend on `T` is only reported at the template
    expect_analysis_errors("func f<T>(T a) {\n    T x <- a;\n    x <- a;\n}\nfunc g() { f<i32>(1); f<bool>(true); }", "3:10 " + get_message("a"));
    //`=` only gives a new value if `T` is not a reference
    expect_analysis_errors("func f<T>(T a, T b) {\n    T x <- a;\n    a = b;\n}\nfunc g(ref i32 r) {\n    f<i32>(1, 2);\n    f<ref i32>(r, r);\n}", "7:5 `f<ref i32>` cannot be used: `a` may have been moved, so it cannot be used until it gets a new value (3:5).\n");
}

TEST(moved_variable_check, constant_around_a_lambda) {
    //the constant and the variable of the lambda are both the first one of their function
    expect_analysis_errors("func f() { const i32 a = 1; []() { i32 b = 2; i32 c <- b; i32 d = a; }(); }", "");
    expect_analysis_errors("if (true) { const i32 a = 1; []() { i32 b = 2; i32 c <- b; i32 d = a; }(); }", "");
}

TEST(moved_variable_check, damaged_source_does_not_crash) {
    expect_no_crash_if_damaged("i32 a = 1; module m { i32 b <- a; if (b > 0) { i32 c <- b; } else { b++; } } a = 2; func f(owned ref i32 x) { owned ref i32 y <- x; x <- y; y := null; f(<- true ? x : y); }");
}
