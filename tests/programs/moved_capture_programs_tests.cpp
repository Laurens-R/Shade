//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "run_source.hpp"

namespace {
    /// `noisy` prints 100 more than its number when it is released. The destructors of `guard` and `owner` call a lambda, so it still runs after a `return`.
    constexpr std::string_view types = R"(
string output = "";
func print(string s) { output += (s ? s : "null") + " "; }
func print(i64 n) { print(string(n)); }
struct noisy { i64 id = 0; constructor() { } constructor(i64 i) { id = i; } destructor() { print(100 + id); } }
struct guard { ref func() f; destructor() { f(); } }
struct owner { owned ref func() f; destructor() { f(); } }
)";

    /// Calls `test`, and compares everything that has been printed when it has ended. No block of memory may be left.
    void expect_output(const std::string_view functions, const std::string_view output) {
        expect_run(std::format("{}{}\ntest();\nif (output != \"{}\") {{ print(output); exit 1; }}", types, functions, output), "exit code 0");
    }

    /// The same for a function `t`, of which the number in the result is printed.
    void expect_result(const std::string_view function, const std::string_view call, const std::string_view output) {
        expect_output(std::format("{}\nfunc test() {{ noisy r = {}; print(r.id); }}", function, call), output);
    }
}

TEST(moved_capture_programs, returned_struct_with_a_destructor) {
    //the zero value is stored before the lambda replaces it
    expect_result("func t() -> noisy { noisy n = noisy(1); guard g = { f := () { n = noisy(2); } }; return n; }", "t()", "100 102 1 101 ");
    expect_result("func t() -> noisy { noisy n = noisy(1); guard g = { f := () { print(n.id); } }; return n; }", "t()", "0 100 1 101 ");
    expect_result("func t() -> noisy { noisy n = noisy(1); guard g = { f := () { noisy m <- n; } }; return n; }", "t()", "100 100 1 101 ");
}

TEST(moved_capture_programs, returned_parameter) {
    expect_result("func t(noisy n) -> noisy { guard g = { f := () { n = noisy(2); } }; return n; }", "t(noisy(1))", "100 102 1 101 ");
    //the result goes to the variable that the argument came from
    expect_output("func t(noisy n) -> noisy { guard g = { f := () { n = noisy(2); } }; return n; }\nfunc test() { noisy r = noisy(1); r <- t(<- r); print(r.id); r = t(<- r); print(r.id); }", "100 102 1 100 102 1 101 ");
}

TEST(moved_capture_programs, returned_struct_with_an_owner) {
    constexpr std::string_view holder = "struct holder { owned ref noisy s := null; }\n";
    expect_output(std::string(holder) + "func t() -> holder { holder n = { s := new noisy(1) }; guard g = { f := () { n.s := null; } }; return n; }\nfunc test() { holder r = t(); print(r.s ? r.s.id : 0); }", "1 101 ");
    expect_output(std::string(holder) + "func t() -> holder { holder n = { s := new noisy(1) }; guard g = { f := () { print(n.s :== null ? 0 : 1); n.s := new noisy(2); } }; return n; }\nfunc test() { holder r = t(); print(r.s.id); }", "0 102 1 101 ");
}

TEST(moved_capture_programs, returned_struct_with_strings) {
    constexpr std::string_view text = "struct txt { string s = \"\"; }\n";
    expect_output(std::string(text) + R"(
func t(string p) -> txt { txt n = { s = p + "first" }; guard g = { f := () { n.s = p + "second"; } }; return n; }
func test() { for (i64 i = 0; i < 3; i += 1) { txt r = t("p"); txt a = { s = "third" + i }; txt b = { s = "fourth" + i }; txt c = { s = "fifth" + i }; print(r.s); a.s = ""; } })", "pfirst pfirst pfirst ");
    //the default value of the field is a part of the zero value
    expect_output("struct txt { string s = \"empty\"; }\nfunc t() -> txt { txt n = { s = \"a\" + 1 }; guard g = { f := () { print(n.s); txt m <- n; print(m.s); } }; return n; }\nfunc test() { txt r = t(); print(r.s); }", "empty empty a1 ");
}

TEST(moved_capture_programs, returned_struct_with_a_lambda) {
    constexpr std::string_view holder = "struct holder { owned ref func() -> i64 h := null; string s; }\n";
    expect_output(std::string(holder) + R"(
func t(i64 x) -> holder { string s = "a" + x; holder n = { h := [x]() -> i64 { return x; }, s = s }; guard g = { f := () { print(n.h :== null ? 0 : 1); n.h := [s]() -> i64 { return i64(lengthof(s)); }; print(n.h()); } }; return n; }
func test() { holder r = t(7); print(r.h()); print(r.s); })", "0 2 7 a7 ");
}

TEST(moved_capture_programs, returned_text) {
    expect_output(R"(
func t() -> string { string n = "a" + 1; guard g = { f := () { print(n ? n : "null"); n = "x" + 2; string q = "zz" + 3; print(n); } }; return n; }
func test() { string r = t(); string o = "other" + 1; print(r); })", "null x2 a1 ");
}

TEST(moved_capture_programs, returned_array) {
    //the elements are released from the last to the first
    expect_output("func t() -> noisy[2] { noisy[2] n = { noisy(1), noisy(2) }; guard g = { f := () { n[0] = noisy(3); } }; return n; }\nfunc test() { noisy[2] r = t(); print(r[0].id); }", "100 100 103 1 102 101 ");
    expect_output("func t(bool c) -> string[2] { string[2] n = { \"a\" + 1, \"b\" + 1 }; guard g = { f := () { print(n[1]); n[0] = \"x\" + 1; } }; return c ? n : { \"\", \"c\" }; }\nfunc test() { string[2] r = t(true); string x = \"c\" + 2; print(r[0]); print(r[1]); r = t(false); print(r[1]); }", "null a1 b1 b1 c ");
    expect_output("func t() -> owned ref noisy[2] { owned ref noisy[2] n = { new noisy(1), new noisy(2) }; guard g = { f := () { n[1] := new noisy(3); } }; return n; }\nfunc test() { owned ref noisy[2] r = t(); print(r[1].id); }", "103 2 102 101 ");
    expect_output("func t() -> i32[3] { i32[3] n = { 1, 2, 3 }; guard g = { f := () { print(n[2]); n[2] = 9; } }; return n; }\nfunc test() { i32[3] r = t(); print(r[2]); }", "0 3 ");
}

TEST(moved_capture_programs, returned_number) {
    expect_output("func t() -> i32 { i32 n = 5; guard g = { f := () { print(n); n = 7; } }; return n; }\nfunc test() { i32 r = t(); print(r); }", "0 5 ");
    expect_output("func t(f64 n) -> f64 { guard g = { f := () { print(i64(n)); } }; return n; }\nfunc test() { f64 r = t(5.0); print(i64(r)); }", "0 5 ");
    expect_output("enum color { red, green }\nfunc t(color n) -> color { guard g = { f := () { print(n == color::red ? 1 : 0); } }; return n; }\nfunc test() { color r = t(color::green); print(r == color::green ? 1 : 0); }", "1 1 ");
    //only a variable is moved
    expect_output("func t(i64 n) -> i64 { guard g = { f := () { print(n); } }; return n + 1; }\nfunc test() { print(t(5)); }", "5 6 ");
    expect_output("struct point { i64 x; }\nfunc t(point n) -> i64 { guard g = { f := () { print(n.x); } }; return n.x; }\nfunc test() { print(t({ x = 5 })); }", "5 5 ");
}

TEST(moved_capture_programs, returned_number_with_a_conversion) {
    //the same as for `<-`: an automatic conversion moves the variable, and a written one only uses it
    expect_output("func t(i32 n) -> i64 { guard g = { f := () { print(n); } }; return n; }\nfunc test() { print(t(5)); }", "0 5 ");
    expect_output("func t(i32 n) -> i64 { guard g = { f := () { print(n); } }; return i64(n); }\nfunc test() { print(t(5)); }", "5 5 ");
    expect_output("func t(i32 n) -> string { guard g = { f := () { print(n); } }; return n; }\nfunc test() { print(t(5)); }", "0 5 ");
    expect_output("func t(i32 n) -> string { guard g = { f := () { print(n); } }; return string(n); }\nfunc test() { print(t(5)); }", "5 5 ");
    expect_output("struct point { i32 x; }\nfunc t(bool c, i32 n, point p) -> string { guard g = { f := () { print(n + p.x); } }; return c ? n : p.x; }\nfunc test() { print(t(true, 5, { x = 6 })); print(t(false, 5, { x = 6 })); }", "6 5 11 6 ");
    expect_output("func t(bool c, i32 n, i32 m) -> i64 { guard g = { f := () { print(n * 10 + m); } }; return c ? n : m; }\nfunc test() { print(t(true, 5, 6)); print(t(false, 5, 6)); }", "6 5 50 6 ");
}

TEST(moved_capture_programs, returned_reference) {
    //the lambda refers to the object, which the caller owns now
    expect_output("func t(owned ref noisy n) -> owned ref noisy { guard g = { f := () { print(n.id); n.id = 5; } }; return n; }\nfunc test() { owned ref noisy r <- t(new noisy(1)); print(r.id); }", "1 5 105 ");
    expect_output("func t() -> owned i64[] { owned i64[] n := { 1, 2 }; guard g = { f := () { print(n[1]); n[1] = 5; } }; return n; }\nfunc test() { owned i64[] r <- t(); print(r[1]); }", "2 5 ");
    expect_output("func t(owned ref func() -> i64 n) -> owned ref func() -> i64 { guard g = { f := () { print(n()); } }; return n; }\nfunc test() { string s = \"a\" + 1; owned ref func() -> i64 r <- t([s]() -> i64 { return i64(lengthof(s)); }); print(r()); }", "2 2 ");
    expect_output("func t(ref noisy n) -> ref noisy { guard g = { f := () { print(n.id); n.id = 5; } }; return n; }\nfunc test() { noisy a = noisy(1); ref noisy r := t(a); print(r.id); }", "1 5 105 ");
}

TEST(moved_capture_programs, returned_conditional) {
    constexpr std::string_view both = "func t(bool c) -> noisy { noisy a = noisy(1); noisy b = noisy(2); guard g = { f := () { a = noisy(3); b = noisy(4); } }; return c ? a : b; }";
    expect_result(both, "t(true)", "100 102 104 103 1 101 ");
    expect_result(both, "t(false)", "101 100 104 103 2 102 ");
    //`b` has a flag, and `a` its zero value
    constexpr std::string_view one = "func t(bool c) -> noisy { noisy a = noisy(1); noisy b = noisy(2); guard g = { f := () { a = noisy(3); } }; return c ? a : b; }";
    expect_result(one, "t(true)", "100 102 103 1 101 ");
    expect_result(one, "t(false)", "101 103 2 102 ");
    constexpr std::string_view new_value = "func t(i64 c) -> noisy { noisy a = noisy(1); guard g = { f := () { a = noisy(3); } }; return c == 1 ? a : c == 2 ? noisy(5) : a; }";
    expect_result(new_value, "t(1)", "100 103 1 101 ");
    expect_result(new_value, "t(2)", "101 103 5 105 ");
    expect_result(new_value, "t(3)", "100 103 1 101 ");
    expect_output("func t(bool c, string a, string b) -> string { guard g = { f := () { print(a); print(b); } }; return c ? a : b; }\nfunc test() { print(t(true, \"a\" + 1, \"b\" + 1)); print(t(false, \"a\" + 1, \"b\" + 1)); }", "null b1 a1 a1 null b1 ");
}

TEST(moved_capture_programs, lambda_in_a_lambda) {
    expect_result("func t() -> noisy { noisy n = noisy(1); guard g = { f := () { () { n = noisy(2); }(); } }; return n; }", "t()", "100 102 1 101 ");
    expect_result("func t() -> noisy { noisy n = noisy(1); guard g = { f := [ref n]() { guard h = { f := () { n = noisy(2); } }; } }; return n; }", "t()", "100 102 1 101 ");
    //the variable belongs to the lambda itself
    expect_output("func test() { ref func(noisy) -> noisy make := (noisy n) -> noisy { guard g = { f := () { n = noisy(2); } }; return n; }; noisy r = make(noisy(1)); print(r.id); }", "100 102 1 101 ");
    //a captured variable is not moved by `return`
    expect_output("func test() { i64 n = 5; string s = \"a\" + 1; ref func() -> i64 f := () -> i64 { return n; }; ref func() -> string h := () -> string { return s; }; print(f()); print(n); print(h()); print(s); }", "5 5 a1 a1 ");
}

TEST(moved_capture_programs, lambda_with_an_owner) {
    expect_result("func t() -> noisy { noisy n = noisy(1); owner g = { f := () { n = noisy(2); } }; return n; }", "t()", "100 102 1 101 ");
    expect_result("func t(noisy n) -> noisy { owned ref owner g := new { f := () { n = noisy(2); } }; return n; }", "t(noisy(1))", "100 102 1 101 ");
}

TEST(moved_capture_programs, return_out_of_loops_and_blocks) {
    //the zero value has an empty text
    expect_output(R"(struct txt { string s = ""; }
func t(string p, bool c) -> txt { for (i64 i = 0; i < 3; i += 1) { txt n = { s = p + i }; guard g = { f := () { txt m <- n; print(m.s); } }; if (i == 1 && c) { return n; } if (i == 0) { continue; } txt o <- n; } return { s = "end" }; }
func test() { txt r = t("p", true); string x = "zz" + 1; string y = "yy" + 1; print(r.s); r = t("q", false); print(r.s); })", "p0  p1 q0   end ");
    //the variable is outside the loop
    expect_result("func t() -> noisy { noisy n = noisy(1); for (i64 i = 0; i < 3; i += 1) { guard g = { f := () { n = noisy(10 + i); } }; if (i == 1) { return n; } } return noisy(3); }", "t()", "101 100 111 10 110 ");
    expect_result("func t() -> noisy { while (true) { noisy n = noisy(1); { guard g = { f := () { n = noisy(2); } }; if (n.id == 1) { return n; } } } }", "t()", "100 102 1 101 ");
    //two places to return it, and one path that does not
    expect_result("func t(i64 c) -> noisy { noisy n = noisy(1); guard g = { f := () { n = noisy(2); } }; if (c == 1) { return n; } else if (c == 2) { n = noisy(4); return n; } return noisy(5); }", "t(2)", "101 100 102 4 104 ");
    expect_result("func t(i64 c) -> noisy { noisy n = noisy(1); guard g = { f := () { n = noisy(2); } }; if (c == 1) { return n; } else if (c == 2) { n = noisy(4); return n; } return noisy(5); }", "t(3)", "101 102 5 105 ");
}

TEST(moved_capture_programs, generic_function) {
    constexpr std::string_view function = "func t<T>(T a, T b) -> T { T n <- a; guard g = { f := () { n = T(); } }; return n; }";
    expect_result(function, "t(noisy(1), noisy(2))", "100 100 102 1 101 ");
    expect_output(std::string(function) + "\nfunc test() { print(t(\"a\" + 1, \"b\" + 1)); print(t(i64(5), i64(6))); }", "a1 5 ");
}

TEST(moved_capture_programs, result_goes_to_another_result) {
    expect_result("func make() -> noisy { noisy n = noisy(1); guard g = { f := () { n = noisy(2); } }; return n; } func t() -> noisy { return make(); }", "t()", "100 102 1 101 ");
    expect_result("func make() -> noisy { noisy n = noisy(1); guard g = { f := () { n = noisy(2); } }; return n; } func t() -> noisy { noisy n = make(); guard g = { f := () { n = noisy(3); } }; return n; }", "t()", "100 102 100 103 1 101 ");
    //the lambda sees the variable of the module, which gets the result only afterwards
    expect_output("noisy m = noisy(1);\nfunc t() -> noisy { noisy n <- m; guard g = { f := () { print(m.id); n.id = 7; } }; return n; }\nfunc test() { m = t(); print(m.id); }", "0 107 100 1 ");
}

TEST(moved_capture_programs, large_struct) {
    //the result is written to a block of memory
    expect_output("struct large { i64[1000] values; noisy n; }\nfunc t() -> large { large l; l.n = noisy(1); l.values[999] = 5; guard g = { f := () { print(l.values[999]); l.n = noisy(2); } }; return l; }\nfunc test() { large r; r = t(); print(r.values[999]); print(r.n.id); }", "100 0 100 102 100 5 1 101 ");
}

TEST(moved_capture_programs, moved_to_another_variable) {
    expect_output("func test() { noisy n = noisy(1); guard g = { f := () { print(n.id); n = noisy(2); } }; noisy k <- n; }", "101 0 100 102 ");
    //the move belongs to only one pass, and each pass ends in another way
    expect_output("func test() { for (i64 i = 0; i < 3; i += 1) { noisy n = noisy(i + 1); guard g = { f := () { print(n.id); n = noisy(9); } }; if (i == 0) { continue; } noisy k <- n; if (i == 2) { break; } } }", "1 101 109 102 0 100 109 103 0 100 109 ");
}

TEST(moved_capture_programs, lambda_that_runs_while_a_value_is_replaced) {
    constexpr std::string_view self = "struct self { i64 id = 0; ref func() f := null; destructor() { print(100 + id); if (f) { f(); } } }\n";
    expect_output(std::string(self) + "func test() { self n = { id = 1 }; i64 count = 0; n.f := () { count += 1; if (count == 1) { n = { id = 3 }; } }; n = { id = 2 }; print(n.id); }", "101 102 3 103 ");
    expect_output(std::string(self) + "func test() { self n = { id = 1 }; n.f := () { self m <- n; print(m.id); }; self k = { id = 2 }; n <- k; print(n.id); }", "101 2 102 0 100 ");
    //the elements get their new values one by one, from the last to the first
    expect_output(std::string(self) + "func test() { self[2] n = { { id = 1 }, { id = 2 } }; n[1].f := () { n[0].id = 5; print(n[1].id); }; self[2] k = { { id = 3 }, { id = 4 } }; n <- k; }", "102 4 105 104 103 ");
}

TEST(moved_capture_programs, lambda_that_runs_at_the_end_of_a_block) {
    constexpr std::string_view start = "func test() { noisy n = noisy(1); ref func() show := () { print(n.id); }; for (i64 i = 0; i < 1; i += 1) { n = noisy(5); guard g = { f := () { n = noisy(2); } }; noisy k <- n; ";

    for (const std::string_view end : {"", "break;", "continue;"}) {
        SCOPED_TRACE(end);
        expect_output(std::string(start) + std::string(end) + " } show(); }", "101 105 100 2 102 ");
    }

    //the text of the loop does not change with the variable
    expect_output("func test() { string s = \"a\" + 1; foreach (char c in s) { guard g = { f := () { s = \"b\" + 2; string t = \"zz\" + 3; } }; print(string(c)); } print(s); }", "a 1 b2 ");
}

TEST(moved_capture_programs, variable_without_a_zero_value) {
    constexpr std::string_view file = "struct file { i64 id; constructor(i64 i) { id = i; } destructor() { print(100 + id); } }\n";
    //nothing in a `sizeof` runs, so that lambda does not refer to the variable
    expect_output(std::string(file) + "func t() -> file { file n = file(1); u64 s = sizeof(() -> i64 { return n.id; }); return n; }\nfunc test() { file r = t(); print(r.id); }", "1 101 ");
    //a copy stays in the lambda
    expect_output("struct point { i64 id; constructor(i64 i) { id = i; } }\nfunc t() -> point { point n = point(1); guard g = { f := [n]() { print(n.id); } }; return n; }\nfunc test() { point r = t(); print(r.id); }", "1 1 ");
}
