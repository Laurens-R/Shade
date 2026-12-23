//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "analyzed_source.hpp"

/// The statements are on the third line, after everything that they need.
static void expect_statement_errors(const std::string_view statements, const std::string_view errors) {
    expect_analysis_errors(std::format("struct point {{ i32 x; }} enum color {{ red }} func use(i32 a) {{ }} func look(ref point a) {{ }} func show(string a) {{ }} func take(owned ref point a) {{ }}\nfunc f(bool c, point p, ref point r, ref string t, string s, ptr i32 q, owned i32[] d) {{\n{} }}", statements), errors);
}

TEST(null_value_check, value_that_cannot_be_null) {
    expect_statement_errors("i32 a = null;", "3:9 A value of the type `i32` cannot be null.\n");
    expect_statement_errors("i32 a <- null;", "3:10 A value of the type `i32` cannot be null.\n");
    expect_statement_errors("bool a = null;", "3:10 A value of the type `bool` cannot be null.\n");
    expect_statement_errors("color a = null;", "3:11 A value of the type `color` cannot be null.\n");
    expect_statement_errors("p = null;", "3:5 A value of the type `point` cannot be null.\n");
    expect_statement_errors("i32[2] a = null;", "3:12 A value of the type `i32[2]` cannot be null.\n");
    expect_statement_errors("i32 a = c ? null : null;", "3:11 A value of the type `i32` cannot be null.\n");
    expect_statement_errors("point a = { x = null };", "3:17 A value of the type `i32` cannot be null.\n");
    expect_statement_errors("i32[2] a = { 1, null };", "3:17 A value of the type `i32` cannot be null.\n");
    expect_statement_errors("use(null);", "3:5 A value of the type `i32` cannot be null.\n");
    expect_statement_errors("exit null;", "3:6 A value of the type `i32` cannot be null.\n");
    expect_analysis_errors("func f() -> i32 { return null; }", "1:26 A value of the type `i32` cannot be null.\n");
}

TEST(null_value_check, value_behind_a_reference) {
    expect_statement_errors("r = null;", "3:5 A value of the type `point` cannot be null.\n");
    expect_statement_errors("q = null;", "3:5 A value of the type `i32` cannot be null.\n");
    expect_statement_errors("d = null;", "3:5 The elements of an array cannot be null. Use `:= null` to refer to no array.\n");
    expect_statement_errors("t = null; r := null; q := null; d := null;", "");
}

TEST(null_value_check, value_that_can_be_null) {
    expect_statement_errors("string a = null; s <- null; ref point b := null; ref point e <- null; ptr i32 g := null; owned i32[] h := null;", "");
    expect_statement_errors("show(null); look(null); take(null); take(<- null); ref func() x := null;", "");
    expect_statement_errors("string a = c ? null : s; ref point b := c ? r : null; owned ref point e := c ? new point() : null;", "");
    expect_statement_errors("s == null; r :== null; if (r !== null) { }", "");
    expect_analysis_errors("func f() -> string { return null; } func g() -> ref i32 { return null; }", "");
    expect_analysis_errors("struct s { string a = null; ref i32 b := null; } func f(ref i32 a := null, string b = null) { }", "");
}

TEST(null_value_check, null_without_a_type) {
    expect_statement_errors("null;", "3:1 `null` has no type here, because nothing around it determines one.\n");
    expect_statement_errors("c ? null : null;", "3:3 `null` has no type here, because nothing around it determines one.\n");
}

TEST(null_value_check, default_values) {
    expect_analysis_errors("struct s { i32 a = null; }", "1:20 A value of the type `i32` cannot be null.\n");
    expect_analysis_errors("func f(i32 a = null) { }", "1:16 A value of the type `i32` cannot be null.\n");
}

TEST(null_value_check, generic_code) {
    //whether `T` can be null is only known in the instance
    expect_analysis_errors("func f<T>(T x) { T a <- null; }\nfunc g(string s) { f(s); }", "");
    expect_analysis_errors("func f<T>(T x) { T a <- null; }\nfunc g(i32 i) { f(i); f(i); }", "2:17 `f<i32>` cannot be used: A value of the type `i32` cannot be null (1:25).\n");
    expect_analysis_errors("func f<T>(T x) { i32 a = null; }\nfunc g(i32 i, string s) { f(i); f(s); }", "1:26 A value of the type `i32` cannot be null.\n");
}

TEST(null_value_check, damaged_source) {
    expect_no_crash_if_damaged("func use(string s) { } func f(ref i32 r, bool c) -> string { r := null; string s <- null; use(null); return c ? null : s; }");
}
