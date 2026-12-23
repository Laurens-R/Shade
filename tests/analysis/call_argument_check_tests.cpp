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

TEST(call_argument_check, damaged_source) {
    expect_no_crash_if_damaged("struct s { i32 x; func m(i32 a) { } } func f(i32 a, i32 b = 1) { } func g(s p, ref func(i32) h) { f(1, 2); p.m(1); h(1); }");
}
