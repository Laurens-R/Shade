//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/meta/function_definition.hpp>

#include "analyzed_source.hpp"

namespace {
    /// The functions on the way back, such as "`b`, `c`". Empty if the macro calls itself directly.
    std::string error(const std::string_view position, const std::string_view macro, const std::string_view way = "") {
        return std::format("{} The macro `{}` cannot call itself.{}\n", position, macro, way.empty() ? "" : std::format(" It does so through {}.", way));
    }

    /// The code is the second line, in a function `f` that the macro `item::constructor` calls. Any constructor of `item` in it completes the circle.
    void expect_constructor_counts(const std::string_view code, const bool is_circle) {
        const auto source = std::format("struct item {{ i32 id; @macro constructor() {{ f(box, items, false); }} constructor(i32 i) {{ id = i; }} }} struct holder {{ item a; i32 b; }} struct plain {{ i32 a; }} ref holder box; owned item[] items; item shared = item(1); i32 n = 2;\n"
                                        "func f(ref holder h, item[] list, bool c) {{ {} }}", code);
        expect_analysis_errors(source, is_circle ? error("1:46", "item::constructor", "`f`") : "");
    }
}

TEST(macro_circle_check, circles_with_a_macro) {
    expect_analysis_errors("@macro\nfunc a() { a(); }", error("2:12", "a"));
    expect_analysis_errors("@macro\nfunc a() { b(); }\nfunc b() { a(); }", error("2:12", "a", "`b`"));
    expect_analysis_errors("@macro\nfunc a() { b(); }\nfunc b() { c(); }\nfunc c() { a(); }", error("2:12", "a", "`b`, `c`"));
    //also if the macro is not the first function
    expect_analysis_errors("func b() { a(); }\n@macro\nfunc a() { b(); }", error("3:12", "a", "`b`"));
}

TEST(macro_circle_check, no_circle_or_no_macro) {
    expect_analysis_errors("func a() { b(); } func b() { a(); }", "");
    expect_analysis_errors("@macro func a() { } @macro func b() { a(); a(); } func c() { b(); a(); }", "");
    //the macro calls a circle, but is not a part of it
    expect_analysis_errors("func a() { b(); } func b() { a(); } @macro func c() { a(); } func d() { c(); }", "");
    expect_analysis_errors("@macro func a(i32 x) { a(\"\"); } func a(string x) { }", "");
}

//the first macro in the source, at its first call that stays in the circle
TEST(macro_circle_check, one_error_for_each_circle) {
    expect_analysis_errors("func other() { }\n@macro func a() { other(); b(); b(); }\n@macro func b() { a(); }", error("2:28", "a", "`b`"));
    expect_analysis_errors("@macro func a() { a(); }\n@macro func b() { b(); }", error("1:19", "a") + error("2:19", "b"));
    //the way back is the shortest one
    expect_analysis_errors("@macro func a() { b(); }\nfunc b() { c(); d(); }\nfunc c() { d(); }\nfunc d() { a(); }", error("1:19", "a", "`b`, `d`"));
}

TEST(macro_circle_check, the_function_is_marked) {
    analyzed_source source("@macro func a() { b(); } func b() { a(); }");
    EXPECT_TRUE(source.get_function("a")->has_errors);
    EXPECT_FALSE(source.get_function("b")->has_errors);
}

//see the table in /docs/compiler/code-analysis.md#macros-that-call-themselves
TEST(macro_circle_check, call_that_cannot_be_reached) {
    expect_analysis_errors("@macro func a() { return; a(); }", error("1:27", "a"));
    expect_analysis_errors("@macro func a() { if (false) { a(); } }", error("1:32", "a"));
    expect_analysis_errors("@macro func a() { exit; a(); }", error("1:25", "a"));
}

TEST(macro_circle_check, methods_and_constructors) {
    expect_analysis_errors("struct s { @macro func f() { g(); } func g() { this.f(); } }", error("1:30", "s::f", "`s::g`"));
    expect_analysis_errors("struct s { @macro constructor(i32 i) { s x = s(1); } }", error("1:46", "s::constructor"));
    expect_analysis_errors("struct s { @macro constructor(i32 i) { owned ref s x := new s(1); } }", error("1:61", "s::constructor"));
}

TEST(macro_circle_check, constructor_for_a_zero_value) {
    expect_constructor_counts("", false);
    expect_constructor_counts("item x = item(1);", false);
    expect_constructor_counts("item x;", true);
    expect_constructor_counts("item();", true);
    expect_constructor_counts("item[2] x;", true);
    expect_constructor_counts("holder x;", true);
    expect_constructor_counts("owned ref holder x := new holder();", true);
    expect_constructor_counts("ref item x;", false);
    expect_constructor_counts("plain x;", false);
    expect_constructor_counts("foreach (item x in list) { }", false);
}

TEST(macro_circle_check, elements_of_a_new_array) {
    expect_constructor_counts("owned item[] x := item[3];", true);
    expect_constructor_counts("owned item[] x := item[n];", true);
    expect_constructor_counts("owned item[] x := item[0];", false);
    expect_constructor_counts("owned plain[] x := plain[3];", false);
}

//the call is at the declaration of the field
TEST(macro_circle_check, field_of_a_constructor) {
    expect_analysis_errors("struct part { @macro constructor() { make(); } }\nstruct whole {\n    i32 b;\n    part a;\n    @macro constructor(i32 i) { }\n}\nfunc make() { whole(1); }", error("1:38", "part::constructor", "`make`, `whole::constructor`"));
    expect_analysis_errors("struct whole {\n    i32 b;\n    part a;\n    @macro constructor(i32 i) { }\n}\nstruct part { constructor() { whole(1); } }", error("3:10", "whole::constructor", "`part::constructor`"));
}

//see /docs/language/types/references.md#moving
TEST(macro_circle_check, zero_value_that_a_move_leaves_behind) {
    expect_constructor_counts("item x <- h.a;", true);
    expect_constructor_counts("item x <- list[0];", true);
    expect_constructor_counts("item x <- shared;", true);
    expect_constructor_counts("item x <- c ? h.a : item(1);", true);
    expect_constructor_counts("i32 x <- h.b;", false);
    expect_constructor_counts("item x = h.a;", false);
    expect_constructor_counts("item y = item(1); item x <- y;", false);
}

//only a lambda that refers to the variable can still use it
TEST(macro_circle_check, move_of_a_captured_variable) {
    expect_constructor_counts("item y = item(1); var g := [ref y]() { }; item x <- y;", true);
    expect_constructor_counts("item y = item(1); var g := [y]() { }; item x <- y;", false);
}

TEST(macro_circle_check, destructor) {
    expect_analysis_errors("struct s { i32 a; destructor() { f(); } } @macro func f() { s x = { a = 1 }; }", "");
}

TEST(macro_circle_check, function_values_and_lambdas) {
    expect_analysis_errors("@macro func a() { ref func() f := a; f(); }", "");
    expect_analysis_errors("@macro func a() { []() { a(); }(); }", "");
}

TEST(macro_circle_check, generic_code) {
    //only at the template, also if it is used
    expect_analysis_errors("@macro func a<T>(T x) { a<T>(x); }\na<i32>(1);\na<u8>(1);", error("1:25", "a"));
    expect_analysis_errors("struct s<T> { T v; @macro func f() { g(); } func g() { f(); } }\nfunc test(s<i32> x) { x.f(); }", error("1:38", "s::f", "`s::g`"));
}

//the template does not know which function it calls, so the error is at the place of use
TEST(macro_circle_check, circle_of_an_instance) {
    expect_analysis_errors("struct p { func go() { a<p>(this); } }\nstruct q { func go() { } }\n@macro func a<T>(ref T x) { x.go(); }\nfunc test(q y) { a<q>(y); }", "1:24 `a<p>` cannot be used: The macro `a<p>` cannot call itself. It does so through `p::go` (3:31).\n");
}

TEST(macro_circle_check, function_with_errors) {
    const analyzed_source source("@macro func a() { b(); } func b() { a(); i32 x = null; }");
    EXPECT_EQ(source.context.get_errors().size(), 2) << source.describe_errors();
}
