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
    expect_analysis_errors(std::format("struct point {{ i32 x; func move(i32 a, i32 b = 1) {{ }} }} struct file {{ constructor(string path, bool write = false) {{ }} }} func none() {{ }} func two(i32 a, i32 b) {{ }} func some(i32 a, i32 b = 1, i32 c = 2) {{ }} func generic<T>(T a) {{ }}\nfunc f(point p, ref func(i32) g) {{\n{} }}", statements), errors);
}

TEST(call_argument_check, too_many_arguments) {
    expect_statement_errors("none(1);", "3:1 The number of arguments is 1, but this function needs 0.\n");
    expect_statement_errors("two(1, 2, 3);", "3:1 The number of arguments is 3, but this function needs 2.\n");
    expect_statement_errors("some(1, 2, 3, 4);", "3:1 The number of arguments is 4, but this function needs 1 to 3.\n");
    expect_statement_errors("p.move(1, 2, 3);", "3:3 The number of arguments is 3, but this function needs 1 to 2.\n");
    expect_statement_errors("g(1, 2);", "3:2 The number of arguments is 2, but this function needs 1.\n");
    expect_statement_errors("generic(1, 2);", "3:1 The number of arguments is 2, but this function needs 1.\n");
    //the type of the list is not known, but that is not another problem
    expect_statement_errors("none({ x = 1 });", "3:1 The number of arguments is 1, but this function needs 0.\n");
}

TEST(call_argument_check, missing_arguments) {
    expect_statement_errors("two(1);", "3:1 The number of arguments is 1, but this function needs 2.\n");
    expect_statement_errors("some();", "3:1 The number of arguments is 0, but this function needs 1 to 3.\n");
    expect_statement_errors("p.move();", "3:3 The number of arguments is 0, but this function needs 1 to 2.\n");
    expect_statement_errors("g();", "3:2 The number of arguments is 0, but this function needs 1.\n");
}

TEST(call_argument_check, constructors) {
    expect_statement_errors("file a = file(\"a\", true, 1);", "3:10 The number of arguments is 3, but this function needs 1 to 2.\n");
    expect_statement_errors("owned ref file a := new file(\"a\", true, 1);", "3:25 The number of arguments is 3, but this function needs 1 to 2.\n");
}

TEST(call_argument_check, valid_calls) {
    expect_statement_errors("none(); two(1, 2); some(1); some(1, 2); some(1, 2, 3); p.move(1); p.move(1, 2); g(1); generic(1);", "");
    expect_statement_errors("file a = file(\"a\"); file b = file(\"a\", true); ref func() h := none; point q = point();", "");
}

TEST(call_argument_check, generic_code) {
    expect_analysis_errors("func none() { } func f<T>(T a) { none(a); }\nfunc g() { f(1); f(\"\"); }", "1:34 The number of arguments is 1, but this function needs 0.\n");
    expect_analysis_errors("struct point { func m(i32 a) { } } func f<T>(T a) { a.m(); }\nfunc g(point p) { f(p); }", "2:19 `f<point>` cannot be used: The number of arguments is 0, but this function needs 1 (1:55).\n");
}

//see /docs/language/functions.md#variable-arguments
TEST(call_argument_check, variable_arguments) {
    const std::string code = "struct point { i32 x; } struct file { i32 x; destructor() { } } struct list { ptr u8[2] items; }\n@external_c(library = \"a\") ref func call(string format, i32 count = 1, ...);\nfunc f(point p, const file h, ref file r, string s, i32[] items, const i32[4] fixed, const list l, ptr i32 a) {\n";

    expect_analysis_errors(code + "call(); }", "4:1 The number of arguments is 0, but this function needs at least 1.\n");
    expect_analysis_errors(code + "call(\"\"); call(\"\", 2); call(\"\", 2, p, s, s + \"a\", null, 5, items, fixed, l.items, a, ptr(s), ptr(items), point { x = 1 }, true); }", "");
    expect_analysis_errors(code + "call(\"\", s); }", "4:10 A value of the type `string` cannot be converted to `i32` automatically.\n");
    expect_analysis_errors(code + "call(\"\", 2, h); }", "4:13 A value of the type `const file` cannot be exchanged with a C function.\n");
    expect_analysis_errors(code + "call(\"\", 2, r); }", "4:13 A value of the type `file` cannot be exchanged with a C function.\n");
    expect_analysis_errors(code + "owned ref point o := new point(); owned i32[] n := i32[4]; call(\"\", 2, o, n); o.x = 1; n[0] = 1; }", "");
    expect_analysis_errors(code + "owned ref file o := new file(); call(\"\", 2, o); }", "4:45 A value of the type `file` cannot be exchanged with a C function.\n");
    expect_analysis_errors(code + "u8 b; call(\"\", 2, <- b, <- s); i32 c = call; }", "4:40 `call` has variable arguments, so it can only be called, and not be used as a value.\n");
}

//the parser has already converted the arguments for `...`, so only the others are left for the code analysis
TEST(call_argument_check, conversions_of_variable_arguments) {
    analyzed_source source("@external_c(library = \"a\") ref func call(i64 first, ...);\nfunc f(u8 a, f32 b, ref u8 r) { call(a, a, b, r, 1); }");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("f")), "call[i64(a) i32(a) f64(b) i32(r) 1]");
}

TEST(call_argument_check, damaged_source) {
    expect_no_crash_if_damaged("struct s { i32 x; func m(i32 a) { } } func f(i32 a, i32 b = 1) { } func g(s p, ref func(i32) h) { f(1, 2); p.m(1); h(1); }");
    expect_no_crash_if_damaged("@external_c(library = \"a\", platform = \"macos\") ref func c(string x, i32 y = 1, ...); func c(i32 x) { } func f(u8 a) { c(\"\", 1, a, null, 2.5); c(1); }");
}
