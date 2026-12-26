//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/meta/function_definition.hpp>

#include "analyzed_source.hpp"

namespace {
    std::string get_message(const std::string_view variable) {
        return std::format("`{}` is released when the function ends, so a reference to it cannot be returned.\n", variable);
    }

    std::string get_lambda_message(const std::string_view variable) {
        return std::format("This lambda refers to `{}`, which is released when the function ends. Capture a copy of it instead.\n", variable);
    }

    constexpr std::string_view declarations = "struct point { i32 x; i32[2] v; } struct node { i32 value; point p; ref node next; }\n";

    /// The function is on the second line.
    void expect_released_errors(const std::string_view function, const std::string_view errors) {
        expect_analysis_errors(std::string(declarations) + std::string(function), errors);
    }
}

TEST(released_object_check, local_variables) {
    expect_released_errors("func f() -> ref i32 { i32 x = 1; return x; }", "2:41 " + get_message("x"));
    expect_released_errors("func f() -> const ref i32 { i32 x = 1; return x; }", "2:47 " + get_message("x"));
    expect_released_errors("func f() -> ptr i32 { i32 x = 1; return x; }", "2:41 " + get_message("x"));
    expect_released_errors("func f() -> ref string { string x = \"a\"; return x; }", "2:49 " + get_message("x"));
    expect_released_errors("func f() -> i32 { i32 x = 1; return x; }", "");
}

TEST(released_object_check, parameters) {
    expect_released_errors("func f(i32 x) -> ref i32 { return x; }", "2:35 " + get_message("x"));
    expect_released_errors("func f(ref i32 x) -> ref i32 { return x; }", "");
    expect_released_errors("func f(const ref i32 x) -> const ref i32 { return x; }", "");
    expect_released_errors("func f(ptr i32 x) -> ptr i32 { return x; }", "");
}

TEST(released_object_check, parts) {
    expect_released_errors("func f(node n) -> ref i32 { return n.value; }", "2:36 " + get_message("n"));
    expect_released_errors("func f(node n) -> ref i32 { return n.p.x; }", "2:36 " + get_message("n"));
    expect_released_errors("func f(node n) -> ref i32 { return n.p.v[1]; }", "2:36 " + get_message("n"));
    expect_released_errors("func f() -> ref i32 { i32[2] a; return a[0]; }", "2:40 " + get_message("a"));
}

TEST(released_object_check, parts_behind_a_reference) {
    expect_released_errors("func f(node n) -> ref node { return n.next; }", "");
    expect_released_errors("func f(node n) -> ref i32 { return n.next.value; }", "");
    expect_released_errors("func f(ref node n) -> ref i32 { return n.value; }", "");
    expect_released_errors("func f(ptr node n) -> ref i32 { return n.value; }", "");
    expect_released_errors("func f(i32[] a) -> ref i32 { return a[0]; }", "");
    expect_released_errors("func f(ref node[2] a) -> ref node { return a[0]; }", "");
}

TEST(released_object_check, arrays) {
    expect_released_errors("func f() -> i32[] { i32[2] a; return a; }", "2:38 " + get_message("a"));
    expect_released_errors("func f(i32[2] a) -> const i32[] { return a; }", "2:42 " + get_message("a"));
    expect_released_errors("func f(node n) -> i32[] { return n.p.v; }", "2:34 " + get_message("n"));
    expect_released_errors("func f() -> i32[] { owned i32[] a := { 1 }; return a; }", "2:52 " + get_message("a"));
    expect_released_errors("func f() -> i32[] { owned i32[][] a := { { 1 } }; return a[0]; }", "2:58 " + get_message("a"));
    expect_released_errors("func f() -> ref i32 { owned i32[] a := { 1 }; return a[0]; }", "2:54 " + get_message("a"));
    expect_released_errors("func f(i32[] a) -> i32[] { i32[] b := a; return b; }", "");
    expect_released_errors("func f() -> owned i32[] { owned i32[] a := { 1 }; return a; }", "");
    expect_released_errors("func f() -> i32[2] { i32[2] a; return a; }", "");
}

TEST(released_object_check, objects_with_an_owner) {
    expect_released_errors("func f(owned ref node n) -> ref node { return n; }", "2:47 " + get_message("n"));
    expect_released_errors("func f() -> ptr point { owned ref point p := new point(); return p; }", "2:66 " + get_message("p"));
    expect_released_errors("func f() -> ref i32 { owned ref point p := new point(); return p.x; }", "2:64 " + get_message("p"));
    expect_released_errors("struct tree { owned ref tree left; i32 x; } func f(tree t) -> ref tree { return t.left; }", "2:81 " + get_message("t"));
    expect_released_errors("func f(owned ref point[] a) -> ref point { return a[0]; }", "2:51 " + get_message("a"));
    expect_released_errors("func f(bool c, owned ref node n, node m) -> const ref node { return c ? n : m; }", "2:73 " + get_message("n"));
}

TEST(released_object_check, objects_that_something_else_owns) {
    expect_released_errors("func f(owned ref node n) -> owned ref node { return n; }", "");
    //the array and the object only refer to these
    expect_released_errors("func f(owned (ref node)[] a) -> ref node { return a[0]; }", "");
    expect_released_errors("func f(owned ref node n) -> ref node { return n.next; }", "");
    expect_released_errors("func f(owned ref node n) -> ref i32 { return n.next.value; }", "");
    expect_released_errors("func f(bool c, owned ref node n, ref node m) -> ref node { ref node o := n; return c ? o : m; }", "");
    expect_released_errors("struct tree { owned ref tree left; func f() -> ref tree { return left; } func g(ref tree t) -> ref tree { return t.left; } }", "");
    expect_released_errors("owned ref node m := null; func f() -> ref node { return m; }", "");
}

TEST(released_object_check, references_in_local_variables) {
    expect_released_errors("func f(ref node n) -> ref node { ref node m := n; return m; }", "");
    expect_released_errors("func f(ref node n) -> ref node { ref node m := n; return m.next; }", "");
    expect_released_errors("func f(node[] a) -> ref node { foreach (ref node n in a) { return n; } return null; }", "");
}

TEST(released_object_check, both_branches) {
    expect_released_errors("func f(bool c, i32 x, i32 y) -> const ref i32 { return c ? x : y; }", "2:60 " + get_message("x"));
    expect_released_errors("func f(bool c, i32 x, const ref i32 y) -> const ref i32 { return c ? x : y; }", "");
}

TEST(released_object_check, values_that_exist_longer) {
    expect_released_errors("i32 m = 1; func f() -> ref i32 { return m; }", "");
    expect_released_errors("struct s { i32 x; func a() -> ref i32 { return x; } func b() -> ref i32 { return this.x; } func c() -> ref s { return this; } }", "");
    expect_released_errors("func f() -> ref node { return null; }", "");
}

TEST(released_object_check, lambdas) {
    expect_released_errors("func f() -> owned ref func() { i32 x = 1; return [ref x]() { x = 2; }; }", "2:55 " + get_lambda_message("x"));
    expect_released_errors("func f(i32 x) -> owned ref func() { return [ref x]() { x = 2; }; }", "2:49 " + get_lambda_message("x"));
    expect_released_errors("func f(i32 x) -> owned ref func(i32) -> i32 { return [x](i32 y) -> i32 { return x + y; }; }", "");
    expect_released_errors("func f(ref node n) -> owned ref func() { return [ref n]() { n.value = 1; }; }", "");
    expect_released_errors("func f() -> owned ref func() { return () { }; }", "");
    expect_released_errors("i32 m = 1; func f() -> owned ref func() { return () { m = 2; }; }", "");
}

//see /docs/language/functions.md#lifetime-of-a-lambda
TEST(released_object_check, lambdas_without_an_owner) {
    constexpr std::string_view message = "This lambda only exists until the end of its block, so it cannot be returned as a `ref func`. Return an `owned ref func` instead.\n";
    const auto expect_error = [&](const std::string_view function, const std::string_view position) { expect_released_errors(function, std::format("{} {}", position, message)); };

    expect_error("func f() -> ref func() { return () { }; }", "2:33");
    expect_error("func f(i32 x) -> ref func() -> i32 { return [x]() -> i32 { return x; }; }", "2:45");
    //this is reported once, also if a captured variable is released too
    expect_error("func f(i32 x) -> ref func() { return [ref x]() { x = 2; }; }", "2:38");
    //only if it holds for both branches, and `null` can be returned
    expect_error("func f(bool c) -> ref func() { return c ? () { } : () { }; }", "2:43");
    expect_released_errors("func f(bool c, ref func() g) -> ref func() { return c ? () { } : g; }", "");
    expect_released_errors("func f(bool c, ref func() g) -> ref func() { return c ? g : () { }; }", "");
    expect_released_errors("func f(bool c) -> ref func() { return c ? () { } : null; }", "");
    //a function in a lambda, a method and generic code
    expect_error("func f() { var g := () -> ref func() { return () { }; }; }", "2:47");
    expect_error("struct s { i32 x; func get() -> ref func() { return () { x = 1; }; } }", "2:53");
    expect_error("func f<T>(T x) -> ref func() { return () { }; }", "2:39");
    expect_error("func f<T>(T x) -> ref func() -> T { return [x]() -> T { return x; }; }\nf<i32>(1);", "2:44");

    analyzed_source source("func f<T>(ref func() -> i32 g) -> T { return g; }\nfunc h<T>() -> T { return () { }; }\nh<ref func()>();");
    EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();

    //only what comes directly after `return` is checked
    expect_released_errors("struct s { ref func() f; } func f() -> s { return { f := () { } }; }", "");
    expect_released_errors("func f() -> ref func()[2] { return { () { }, null }; }", "");
    expect_released_errors("func f() -> ref func() { ref func() g := () { }; return g; }", "");
    //with an owner it exists as long as that owner
    expect_released_errors("func f(bool c) -> owned ref func() { return c ? () { } : () { }; }", "");
}

TEST(released_object_check, lambdas_that_refer_to_an_owned_object) {
    const auto get_owned_message = [](const std::string_view variable) { return std::format("This lambda refers to the object or array that `{}` owns, which is released when the function ends.\n", variable); };
    expect_released_errors("func f(owned ref node n) -> owned ref func() { return [ref n]() { n.value = 1; }; }", "2:60 " + get_owned_message("n"));
    expect_released_errors("func f(owned ref node n) -> owned ref func() { return () { n.value = 1; }; }", "2:60 " + get_owned_message("n"));
    expect_released_errors("func f() -> owned ref func() { owned i32[] a := { 1 }; return [ref a]() { a[0] = 1; }; }", "2:68 " + get_owned_message("a"));
    expect_released_errors("func f(i32[] a) -> owned ref func() { return [ref a]() { a[0] = 1; }; }", "");
    expect_released_errors("owned ref node m := null; func f() -> owned ref func() { return () { m.value = 1; }; }", "");
    //the lambda does not leave the function
    expect_released_errors("func f(owned ref node n) { ref func() g := [ref n]() { n.value = 1; }; g(); }", "");
}

TEST(released_object_check, code_in_a_lambda) {
    expect_released_errors("func f() { var g := () -> ref i32 { i32 x = 1; return x; }; }", "2:55 " + get_message("x"));
    expect_released_errors("func f(i32 x) { var g := [ref x]() -> ref i32 { return x; }; }", "");
}

TEST(released_object_check, generic_code) {
    expect_released_errors("func f<T>(T x) -> ref i32 { i32 y = 1; return y; }", "2:47 " + get_message("y"));
    expect_released_errors("struct s<T> { T x; func get() -> ref T { return x; } }", "");

    analyzed_source source("func f<T>(T x) -> ref T { return x; }\ni32 a = 1;\nf<i32>(a);");
    EXPECT_FALSE(source.get_function("f")->has_errors);
    EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
}

TEST(released_object_check, constant_around_a_lambda) {
    //the reference would refer to a copy of the constant in the lambda
    expect_analysis_errors("func f() { const string word = \"a\"; []() -> const ref string { return word; }(); }", "1:71 `word` is released when the function ends, so a reference to it cannot be returned.\n");
    expect_analysis_errors("if (true) { const string word = \"a\"; []() -> const ref string { return word; }(); }", "1:72 `word` is released when the function ends, so a reference to it cannot be returned.\n");
    expect_analysis_errors("func f() { const string word = \"a\"; []() -> string { return word; }(); }", "");
    //a constant of a module exists for the whole program
    expect_analysis_errors("const string word = \"a\"; func f() { []() -> const ref string { return word; }(); }", "");
}

TEST(released_object_check, damaged_source) {
    expect_no_crash_if_damaged("struct s { i32 x; } func f(s a, bool c, ref s r) -> ref s { ref func() g := [ref a]() { a.x = 1; }; return c ? r : null; }");
}
