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
    expect_analysis_errors(std::format("struct file {{ i32 h; destructor() {{ }} }} struct holder {{ file a; }} struct owner {{ owned ref i32 a; }} struct rows {{ owned i32[] a; }} struct plain {{ ref file a; i32[] b; }} func use(file a) {{ }} func look(const ref file a) {{ }} func give() -> file {{ return {{ h = 1 }}; }} func find() -> ref file {{ return null; }}\nfunc f(bool c, file s, ref file r, holder h, owner o, rows w, plain p, file[2] g, owned ref file[] d, owned i32[][] e) {{\n{} }}", statements), errors);
}

static constexpr std::string_view end_of_message = "cannot be copied. Use `<-` to move it.";

TEST(value_copy_check, struct_that_cannot_be_copied) {
    expect_statement_errors("file a = s;", std::format("3:10 A value of the type `file` {}\n", end_of_message));
    expect_statement_errors("s = r;", std::format("3:5 A value of the type `file` {}\n", end_of_message));
    expect_statement_errors("r = s;", std::format("3:5 A value of the type `file` {}\n", end_of_message));
    expect_statement_errors("file a = find();", std::format("3:10 A value of the type `file` {}\n", end_of_message));
    expect_statement_errors("holder a = h;", std::format("3:12 A value of the type `holder` {}\n", end_of_message));
    expect_statement_errors("owner a = o;", std::format("3:11 A value of the type `owner` {}\n", end_of_message));
    expect_statement_errors("rows a = w;", std::format("3:10 A value of the type `rows` {}\n", end_of_message));
    expect_statement_errors("file a = c ? s : give();", std::format("3:14 A value of the type `file` {}\n", end_of_message));
    expect_statement_errors("holder a = { a = s };", std::format("3:18 A value of the type `file` {}\n", end_of_message));
    expect_statement_errors("use(s);", std::format("3:5 A value of the type `file` {}\n", end_of_message));
}

TEST(value_copy_check, branches_of_a_new_value) {
    constexpr std::string_view message = "The result of this `? :` is a new value, and a value of the type `file` cannot be copied to it. Use a `ref` for both branches, or an `if`.";

    expect_statement_errors("const ref file x := c ? s : give();", std::format("3:25 {}\n", message));
    expect_statement_errors("const ref file x := c ? s : h.a;", std::format("3:25 {}\n", message));
    expect_statement_errors("const ref file x := c ? give() : (c ? give() : s);", std::format("3:48 {}\n", message));
    expect_statement_errors("const ref file x := c ? r : give();", std::format("3:25 {}\n", message));
    expect_statement_errors("look(c ? give() : s);", std::format("3:19 {}\n", message));
    expect_statement_errors("i32 x = (c ? s : give()).h;", std::format("3:14 {}\n", message));
    expect_statement_errors("c ? s : give();", std::format("3:5 {}\n", message));
    expect_statement_errors("foreach (var x in c ? g : g) { }", "3:23 The result of this `? :` is a new value, and a value of the type `file[2]` cannot be copied to it. Use a `ref` for both branches, or an `if`.\n");
    expect_statement_errors("use(c ? s : give());", std::format("3:9 A value of the type `file` {}\n", end_of_message));
}

TEST(value_copy_check, branches_that_are_not_copied) {
    expect_statement_errors("ref file x := c ? r : r; look(c ? r : null); i32 y = (c ? r : r).h; const ref file z := c ? give() : file { h = 1 };", "");
    expect_statement_errors("file x <- c ? s : give();", "");
    expect_statement_errors("use(<- c ? s : give());", "");
    expect_statement_errors("const ref file[] x := c ? d : d; const ref plain y := c ? p : { a := null, b := null };", "");
}

TEST(value_copy_check, returned_reference_to_a_branch) {
    constexpr std::string_view types = "struct file { i32 h; destructor() { } }\n";
    expect_analysis_errors(std::format("{}struct s {{ file a; file b; func f(bool c) -> const ref file {{ return c ? a : b; }} }}", types), "2:74 The result of this `? :` is a new value, and a value of the type `file` cannot be copied to it. Use a `ref` for both branches, or an `if`.\n");
    expect_analysis_errors(std::format("{}func f(bool c, file a, file b) -> const ref file {{ return c ? a : b; }}", types), "2:63 `a` is released when the function ends, so a reference to it cannot be returned.\n");
}

TEST(value_copy_check, value_of_a_returned_object) {
    constexpr std::string_view types = "struct file { i32 h; destructor() { } } func make() -> owned ref file { return new file(); } func use(file a) { }\n";
    const auto get_message = [](const std::string_view position) { return std::format("{} This call returns an object with its own memory, and a value of the type `file` cannot be copied out of it. Use an `owned ref` instead.\n", position); };
    expect_analysis_errors(std::format("{}func f() {{ file a = make(); }}", types), get_message("2:21"));
    expect_analysis_errors(std::format("{}func f(file a) {{ a = make(); }}", types), get_message("2:22"));
    expect_analysis_errors(std::format("{}func f() {{ use(make()); }}", types), get_message("2:16"));
    expect_analysis_errors(std::format("{}func f() -> file {{ return make(); }}", types), get_message("2:27"));
    expect_analysis_errors(std::format("{}func f() {{ owned ref file a <- make(); }}", types), "");
}

TEST(value_copy_check, returned_parameters_and_branches) {
    constexpr std::string_view types = "struct file { i32 h; destructor() { } }\n";
    expect_analysis_errors(std::format("{}func f(file a) -> file {{ return a; }} func g(owned ref file a) -> owned ref file {{ return a; }}", types), "");
    expect_analysis_errors(std::format("{}func f(bool c, file a) -> file {{ file b = {{ h = 1 }}; return c ? a : b; }}", types), "");
    expect_analysis_errors(std::format("{}func f(bool c, owned ref file a) -> owned ref file {{ owned ref file b := new file(); return c ? a : b; }}", types), "");
}

TEST(value_copy_check, dynamic_and_fixed_arrays) {
    expect_analysis_errors("func use(i32[2] a) { } func f(i32[] d) -> i32[2] { i32[2] a = d; a = d; use(d); d = a; return d; }", "");
    expect_analysis_errors("struct file { i32 h; destructor() { } } func f(file[] d) { file[2] a = d; }", std::format("1:72 A value of the type `file[]` {}\n", end_of_message));
}

TEST(value_copy_check, new_or_moved_value) {
    expect_statement_errors("file a = give(); a = { h = 2 }; a = file(); holder b = { a = give() }; holder x = { a <- s }; use(give()); use({ h = 1 }); look(r); ref file q := r;", "");
    expect_statement_errors("file a <- s; holder b <- h; use(<- a);", "");
    expect_statement_errors("plain a = p; a = p;", "");
}

TEST(value_copy_check, arrays) {
    expect_statement_errors("file[2] a = g;", std::format("3:13 A value of the type `file[2]` {}\n", end_of_message));
    expect_statement_errors("d = d;", std::format("3:5 A value of the type `owned ref file[]` {}\n", end_of_message));
    expect_statement_errors("e = e;", std::format("3:5 A value of the type `owned i32[][]` {}\n", end_of_message));
    expect_statement_errors("file[1] a = { s };", std::format("3:15 A value of the type `file` {}\n", end_of_message));
    expect_statement_errors("i32[2] a; i32[2] b = a; owned i32[] x := { 1 }; owned i32[] y := { 2 }; x = y; owned string[] z := { \"a\" }; z = z; e[0] = x;", "");
}

TEST(value_copy_check, elements_of_a_foreach) {
    expect_statement_errors("foreach (file x in g) { }", "3:20 An element of the type `file` cannot be copied. Use a `ref` for this variable.\n");
    expect_statement_errors("foreach (ref file x in g) { } foreach (var x in g) { } foreach (ref file x in d) { }", "");
}

TEST(value_copy_check, returned_value) {
    constexpr std::string_view message = "cannot be copied, and only a local variable is moved by `return`. Move it to a local variable first.";
    constexpr std::string_view types = "struct file { i32 h; destructor() { } } struct node { i32 v; }\n";
    expect_analysis_errors(std::format("{}struct s {{ file a; func f() -> file {{ return a; }} }}", types), std::format("2:46 A value of the type `file` {}\n", message));
    expect_analysis_errors(std::format("{}struct s {{ owned ref node a; func f() -> owned ref node {{ return a; }} }}", types), std::format("2:66 A value of the type `owned ref node` {}\n", message));
    expect_analysis_errors(std::format("{}owned i32[] a := {{ 1 }}; func f() -> owned i32[] {{ return a; }}", types), std::format("2:58 A value of the type `owned i32[]` {}\n", message));
    expect_analysis_errors(std::format("{}func f(ref file a) -> file {{ return a; }}", types), std::format("2:37 A value of the type `file` {}\n", message));
    expect_analysis_errors(std::format("{}func f() -> file {{ file a = {{ h = 1 }}; return a; }} func g() -> owned ref node {{ owned ref node n := new node(); return n; }} func h() -> file {{ return f(); }} func i() -> owned i32[] {{ owned i32[] a := {{ 1 }}; return a; }}", types), "");
    expect_analysis_errors(std::format("{}struct s {{ node a; owned ref node b; func f() -> node {{ return a; }} func g() -> ref node {{ return b; }} func h() -> node {{ return b; }} }}", types), "");
}

TEST(value_copy_check, capture_list) {
    expect_statement_errors("ref func() a := [s]() { };", "3:18 `s` has the type `file`, which cannot be copied. Write `ref s`.\n");
    expect_statement_errors("ref func() a := [ref s, p, c]() { }; ref func() b := () { look(s); };", "");
}

TEST(value_copy_check, generic_code) {
    constexpr std::string_view types = "struct file { i32 h; destructor() { } } struct box<T> { T value; func set(T v) { value = v; } func put(T v) { value <- v; } }\n";
    expect_analysis_errors(std::format("{}func f(box<i32> b) {{ b.set(1); }}", types), "");
    expect_analysis_errors(std::format("{}func f(box<file> b, file a) {{ b.put(<- a); }}", types), "");
    expect_analysis_errors(std::format("{}func f(box<file> b, file a) {{ b.set(<- a); }}", types), std::format("2:33 `box<file>::set` cannot be used: A value of the type `file` {} (1:90).\n", end_of_message.substr(0, end_of_message.size() - 1)));
    expect_analysis_errors("struct box<T> { T v; destructor() { } } func f<T>(box<T> a) { box<T> b = a; }\nfunc g(box<i32> a) { f(<- a); }", std::format("1:74 A value of the type `box<T>` {}\n", end_of_message));
}

TEST(value_copy_check, damaged_source) {
    expect_no_crash_if_damaged("struct file { i32 h; destructor() { } } struct pair { i32 a; } func use(pair p) -> pair { pair q = p; ref func() g := [q]() { }; return q; } func f() -> file { file a = { h = 1 }; return a; }");
}
