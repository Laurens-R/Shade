//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <gtest/gtest.h>

#include "analyzed_source.hpp"

TEST(code_analyzer, default_values_are_walked_once) {
    //the error is at the template, so no instance repeats it, and the right definitions are marked
    analyzed_source source("struct s<T> { i32 a = \"x\"; i32 b = 1; }\nfunc f(s<i32> a, s<string> b, i32 c = \"y\") { }\nfunc g() { i32 x = \"z\"; }");
    EXPECT_EQ(source.describe_errors(), "1:24 A value of the type `string` cannot be converted to `i32` automatically.\n2:40 A value of the type `string` cannot be converted to `i32` automatically.\n3:21 A value of the type `string` cannot be converted to `i32` automatically.\n");
    const auto *const type = source.context.get_program_structure().get_type_definition("s", 1);
    EXPECT_TRUE(type->has_errors);
    EXPECT_TRUE(type->fields[0].has_errors);
    EXPECT_FALSE(type->fields[1].has_errors);
    EXPECT_TRUE(source.get_function("f")->has_errors);
    EXPECT_TRUE(source.get_function("f")->arguments[2].has_errors);
    EXPECT_FALSE(source.get_function("f")->arguments[0].has_errors);
}

TEST(code_analyzer, default_values_of_functions_without_a_body) {
    expect_analysis_errors("@external_host func f(i32 a = \"x\");", "1:32 A value of the type `string` cannot be converted to `i32` automatically.\n");
    expect_analysis_errors("struct s<T> { func m(T a = 1) { } }\nstruct p { i32 x; }\nfunc f(s<p> a) { }", "");
    expect_analysis_errors("struct s<T> { func m(T a = 1) { } }\nstruct p { i32 x; }\nfunc f(s<p> a, p b) { a.m(b); }", "3:25 `s<p>::m` cannot be used: A value of the type `i64` cannot be converted to `p` automatically (1:28).\n");
}

TEST(code_analyzer, one_error_for_one_value) {
    expect_analysis_errors("struct file { constructor(string a) { } destructor() { } } func use(owned ref file a) { }\nfunc f(const file a, file b) { i32 x <- null; use(b); i32 y = b; ref i32 z := null; }", "2:41 A value of the type `i32` cannot be null.\n2:51 A `owned ref file` cannot refer to a value of the type `file`.\n2:63 A value of the type `file` cannot be converted to `i32` automatically.\n");
}
