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
    expect_analysis_errors(std::format("struct node {{ i32 value; func run() {{ }} }} func look(ref node n) {{ }} func store(owned ref node n) {{ }} func read(i32[] a) {{ }} func keep(owned i32[] a) {{ }} func make() -> owned ref node {{ return new node(); }} func do(owned ref func() f) {{ }}\nfunc f(bool c, owned ref node n, ref node r, owned i32[] d) {{\n{} }}", statements), errors);
}

static constexpr std::string_view new_message = "An object that is created with `new` needs an owner, so it can only go to an `owned ref`, with `:=` or `<-`.";

TEST(ownership_check, new_object_without_an_owner) {
    expect_statement_errors("new node();", std::format("3:1 {}\n", new_message));
    expect_statement_errors("new node().run();", std::format("3:1 {}\n", new_message));
    expect_statement_errors("i32 x = new node().value;", std::format("3:9 {}\n", new_message));
    expect_statement_errors("bool x = new node() :== r;", std::format("3:10 {}\n", new_message));
    expect_analysis_errors("struct node { i32 value; } func f() -> ref node { return new node(); }", std::format("1:58 {}\n", new_message));
    expect_analysis_errors("struct node { i32 value; } func f() -> node { return new node(); }", std::format("1:54 {}\n", new_message));
}

TEST(ownership_check, new_object_with_an_owner) {
    expect_statement_errors("owned ref node a := new node(); a := new node { value = 1 }; a <- new node(); store(new node()); store(<- new node()); store(make()); make();", "");
    expect_statement_errors("owned ref node a := c ? new node() : null; owned ref node[] b := { new node(), <- a }; do(() { });", "");
}

static constexpr std::string_view returned_message = "The object that this call returns needs an owner, so it can only go to an `owned ref`.";

TEST(ownership_check, returned_object_without_an_owner) {
    expect_statement_errors("ref node a := make();", std::format("3:15 {}\n", returned_message));
    expect_statement_errors("const ref node a := make();", std::format("3:21 {}\n", returned_message));
    expect_statement_errors("ptr node a := make();", std::format("3:15 {}\n", returned_message));
    expect_statement_errors("r := make();", std::format("3:6 {}\n", returned_message));
    expect_analysis_errors("struct node { i32 value; } func make() -> owned ref node { return new node(); } func f() -> ref node { return make(); }", std::format("1:111 {}\n", returned_message));
}

TEST(ownership_check, new_object_for_a_reference_parameter) {
    expect_statement_errors("look(new node()); look(make()); look(c ? make() : new node()); look(r); look(n);", "");
    expect_statement_errors("look(c ? make() : n);", std::format("3:10 {}\n", returned_message));
    constexpr std::string_view types = "struct node { i32 v; } func make() -> owned ref node { return new node(); } func read(const ref node n) { } func write(ptr node n) { } func call(ref func() f) { } func get() -> owned ref func() { return () { }; }\n";
    expect_analysis_errors(std::format("{}func f() {{ read(make()); read(new node()); call(get()); }}", types), "");
    expect_analysis_errors(std::format("{}func f() {{ read(new {{ v = 1 }}); }}", types), "");
    //with overloads, the object fits a `ref` in the same way
    expect_analysis_errors(std::format("{}func g(ref node n) {{ }} func g(i32 x) {{ }} func f() {{ g(make()); g(new node()); }}", types), "");
    //nothing can keep the object after the statement
    expect_analysis_errors(std::format("{}func f() {{ ref node a := new node(); }}", types), std::format("2:23 {}\n", new_message));
    //a `ptr` is never checked, so it would be too easy to keep it
    expect_analysis_errors(std::format("{}func f() {{ write(make()); }}", types), std::format("2:18 {}\n", returned_message));
    expect_analysis_errors(std::format("{}func f() {{ write(new node()); }}", types), std::format("2:18 {}\n", new_message));
}

TEST(ownership_check, returned_object_that_is_used_directly) {
    expect_statement_errors("i32 a = make().value; make().run(); owned ref node b <- make(); b <- make(); b := null;", "");
    //only the value is copied
    expect_statement_errors("node a = make(); a = make(); r = make();", "");
}

TEST(ownership_check, returned_object_in_a_list) {
    expect_statement_errors("owned ref node[] a := { make(), <- make(), new node(), null }; owned ref node[2] b = { make(), c ? make() : new node() };", "");
    expect_statement_errors("owned (ref node)[] a := { r, make() };", std::format("3:30 {}\n", returned_message));
}

TEST(ownership_check, argument_without_a_move) {
    expect_statement_errors("store(n);", "3:7 A `owned ref node` becomes the owner of this value, so it must be moved. Write `<-` before it.\n");
    expect_statement_errors("keep(d);", "3:6 A `owned i32[]` becomes the owner of this value, so it must be moved. Write `<-` before it.\n");
    expect_statement_errors("store(<- n); keep(<- d); keep({ 1, 2 }); keep(i32[3]);", "");
}

TEST(ownership_check, new_array_without_an_owner) {
    expect_analysis_errors("func f() -> i32[] { return { 1, 2 }; }", "1:28 A new array needs an owner, and `i32[]` does not own its array. Use a type with `owned`.\n");
    expect_analysis_errors("func f() -> owned i32[] { return { 1, 2 }; }", "");
    expect_statement_errors("read({ 1, 2 }); read(i32[2]); read(d); d = { 1, 2 }; i32[] a := d; a = { 1 };", "");
}

TEST(ownership_check, returned_array_without_an_owner) {
    constexpr std::string_view types = "struct view { i32[] a; } struct owner { owned i32[] a; } func make() -> owned i32[] { return { 1, 2 }; } func rows() -> owned i32[][] { return { { 1 } }; } func sum(i32[] a) -> i32 { return 1; } func same(i32[] a) -> i32[] { return a; } struct text { constructor(i32[] a) { } }\n";
    constexpr std::string_view message = "A new array needs an owner, and `i32[]` does not own its array. Use a type with `owned`.";
    //the `$` stands before the call that is reported, and is left out of the source
    const auto expect_error = [&](const std::string_view code) {
        const auto marker = code.find('$');
        expect_analysis_errors(std::format("{}{}{}", types, code.substr(0, marker), code.substr(marker + 1)), std::format("2:{} {}\n", marker + 1, message));
    };
    const auto expect_valid = [&](const std::string_view code) { expect_analysis_errors(std::string(types) + std::string(code), ""); };

    expect_error("func f() { i32[] a := $make(); }");
    expect_error("func f(i32[] a) { a := $make(); }");
    expect_error("func f(bool c, i32[] b) { i32[] a := c ? b : $make(); }");
    expect_error("func f(view v) { v.a := $make(); }");
    expect_error("func f() { view v = { a := $make() }; }");
    expect_error("func f() { owned ref view v := new { a := $make() }; }");
    expect_error("func f() { i32[1][] a = { $make() }; }");
    expect_error("func f() -> i32[] { return $make(); }");
    expect_error("func f(bool c, i32[] b) -> i32[] { return c ? $make() : b; }");
    expect_error("i32[] a := $make();");
    expect_analysis_errors(std::format("{}func f() {{ const i32[] a := make(); }}", types), "2:29 A new array needs an owner, and `const i32[]` does not own its array. Use a type with `owned`.\n");

    expect_valid("func f() { owned i32[] a <- make(); a <- make(); a = make(); owned const i32[] b <- make(); }");
    expect_valid("func f(i32[] a) { a = make(); a := same(make()); i32 x = make()[0]; u64 y = lengthof(make()); make(); }");
    expect_valid("func f(bool c, i32[] b) { sum(make()); sum(c ? make() : i32[2]); text t = text(make()); }");
    expect_valid("func f() { owner o = { a <- make() }; owned i32[][] r <- { make(), make() }; foreach (i32[] row in rows()) { } foreach (i32 x in make()) { } i32[2] a = make(); }");
}

TEST(ownership_check, generic_code) {
    expect_analysis_errors("struct node { i32 v; } func f<T>(T a) { new node(); }\nfunc g() { f(1); f(\"\"); }", std::format("1:41 {}\n", new_message));
    expect_analysis_errors("struct box<T> { func add(T a) { } }\nstruct node { i32 v; } func g(box<owned ref node> b, owned ref node n) { b.add(new node()); b.add(<- n); }", "");
    expect_analysis_errors("struct box<T> { func add(T a) { } }\nstruct node { i32 v; } func g(box<node> b) { b.add(new node()); }", std::format("2:52 {}\n", new_message));
}

TEST(ownership_check, damaged_source) {
    expect_no_crash_if_damaged("struct node { i32 v; } func store(owned ref node n, i32[] a) { } func f(owned ref node n) -> owned ref node { store(<- n, { 1 }); return new node(); }");
}
