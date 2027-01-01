//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/module_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <shared/utils/cstring.hpp>

#include "analyzed_source.hpp"

namespace {
    /// The methods on the way to the change, such as "`b`, `c`". Empty if the method changes the struct itself.
    std::string error(const std::string_view position, const std::string_view method, const std::string_view way = "") {
        return std::format("{} The method `{}` changes the value that it is called on, and this is `const`.{}\n", position, method, way.empty() ? "" : std::format(" It does so through {}.", way));
    }

    /// The members are those of the struct `item`, of which the method `test` is called on a constant. They contain that method.
    void expect_method_counts(const std::string_view members, const bool changes_struct, const std::string_view way = "") {
        const auto source = std::format("func call(const ref item value) {{\n    value.test();\n}}\n"
                                        "struct point {{ i32 x; func get() -> i32 {{ return x; }} func set(i32 n) {{ x = n; }} }}\n"
                                        "struct node {{ i32 n; owned ref node child; func set() {{ n = 1; }} }}\n"
                                        "func change(ref i32 n) {{ }} func read(const ref i32 n) {{ }} func change_all(i32[] n) {{ }} func read_all(const i32[] n) {{ }} func change_address(ptr i32 n) {{ }} func read_address(const ptr i32 n) {{ }}\n"
                                        "struct item {{ i32 a; const i32 fixed = 1; u64 number; string text; point part; point[2] parts; i32[3] sizes = {{ 1, 2, 3 }}; owned i32[] list; ref i32 other; ptr i32 address; owned ref node next; ref node[2] nodes;\n{} }}", members);
        expect_analysis_errors(source, changes_struct ? error("2:11", "test", way) : "");
    }

    /// The code is the body of the method.
    void expect_body_counts(const std::string_view body, const bool changes_struct, const std::string_view way = "") {
        expect_method_counts(std::format("func test() {{ {} }}", body), changes_struct, way);
    }

    /// The code is in a function with constants. The method `set` changes its struct, and `get` does not.
    void expect_constant_call(const std::string_view code, const std::string_view errors) {
        const auto source = std::format("struct point {{ i32 x; func get() -> i32 {{ return x; }} func set() {{ x = 1; }} }} struct line {{ point start; ref point other; const point fixed; point[2] points; }}\n"
                                        "func get_point(const ref point p) -> const ref point {{ return p; }} func copy_point(const ref point p) -> point {{ return p; }}\n"
                                        "func f(const ref point r, const ptr point p, const ref line l, ref line m, const point[] list, point[] items, bool c) {{\n{} }}", code);
        expect_analysis_errors(source, errors);
    }
}

TEST(constant_method_check, assignment_to_a_part) {
    for (const auto *const body : {"a = 1;", "this.a = 1;", "a += 1;", "a++;", "--a;", "part.x = 1;", "parts[0].x = 1;", "parts[a].x++;", "sizes[1] = 2;", "text = \"\";", "text += \"\";", "part = { x = 1 };", "this = item();"}) {
        expect_body_counts(body, true);
    }

    //the address of a reference is a part, but not the value that it refers to
    for (const auto *const body : {"next := null;", "other := null;", "address := null;", "list := null;", "nodes[0] := null;"}) {
        expect_body_counts(body, true);
    }

    for (const auto *const body : {"other = 1;", "other++;", "address = 1;", "address[0] = 1;", "list[0] = 1;", "next.n = 1;", "next.child := null;", "nodes[0].n = 1;"}) {
        expect_body_counts(body, false);
    }
}

TEST(constant_method_check, copies_and_other_variables) {
    for (const auto *const body : {"i32 b = a; b = 2;", "point p = part; p.x = 1; p.set(1);", "i32[3] copy = sizes; copy[0] = 1;", "i32 b = sizes[0] + a; b++;", "item other_item; other_item.a = 4;", "point p = { x = a };", "if (a == 1) { return; }"}) {
        expect_body_counts(body, false);
    }
}

TEST(constant_method_check, moved_part) {
    expect_body_counts("owned ref node n <- next;", true);
    expect_body_counts("owned i32[] n <- list;", true);
    expect_body_counts("point p <- part;", true);
    expect_body_counts("point p <- parts[0];", true);
    expect_body_counts("owned ref node n <- a == 1 ? next : null;", true);
    expect_body_counts("owned ref node n <- next.child;", false);
    expect_body_counts("point p; point q <- p;", false);
}

TEST(constant_method_check, reference_to_a_part) {
    for (const auto *const body : {"ref i32 r := a;", "ptr i32 r := a;", "i32[] r := sizes;", "ref item r := this;", "var r := part;", "ref i32 r := part.x;", "ref point r := parts[0];", "ptr i32 r := ptr(sizes);", "change(a);", "change_all(sizes);", "change_address(a);", "change_address(ptr(sizes));", "ref i32 r := other; r := a;"}) {
        expect_body_counts(body, true);
    }

    for (const auto *const body : {"const ref i32 r := a;", "const ptr i32 r := a;", "const i32[] r := sizes;", "const ref item r := this;", "read(a);", "read_all(sizes);", "read_address(a);", "read_address(ptr(sizes));"}) {
        expect_body_counts(body, false);
    }

    //what these refer to is not a part
    for (const auto *const body : {"ref i32 r := other;", "ptr i32 r := address;", "i32[] r := list;", "ref node r := next;", "ref node r := nodes[0];", "ref i32 r := next.n;", "change(other);", "change(list[0]);", "change_all(list);"}) {
        expect_body_counts(body, false);
    }

    //a reference on the left side gets the value, and not the address
    expect_body_counts("i32 b; ref i32 r := b; r = a;", false);
}

//see /docs/language/types/references.md#pointers-to-pointers
TEST(constant_method_check, pointer_to_a_pointer) {
    expect_body_counts("ptr ptr i32 r := address;", true);
    expect_body_counts("const ptr ptr i32 r := address;", false);
}

TEST(constant_method_check, reference_through_a_condition) {
    expect_body_counts("ref item r := a == 1 ? this : null;", true);
    expect_method_counts("func test() { (a == 1 ? this : this).set(); } func set() { a = 1; }", true, "`set`");
    expect_body_counts("var r := (a == 1 ? this : this).part;", true);
    expect_body_counts("const ref item r := a == 1 ? this : null;", false);
    expect_body_counts("ref node r := a == 1 ? nodes[0] : nodes[1];", false);
    expect_body_counts("point p = a == 1 ? part : parts[0]; p.set(1);", false);
}

TEST(constant_method_check, result_of_the_method) {
    expect_method_counts("func test() -> ref point { return part; }", true);
    expect_method_counts("func test() -> ref item { return this; }", true);
    expect_method_counts("func test() -> const ref point { return part; }", false);
    expect_method_counts("func test() -> point { return part; }", false);
    expect_method_counts("func test() -> ref i32 { return other; }", false);
}

TEST(constant_method_check, reference_in_a_new_value) {
    const std::string holder = "func test() { ref_holder h = { r := a }; } }\nstruct ref_holder { ref i32 r;";
    expect_method_counts(holder, true);
    expect_method_counts("func test() { ref_holder h = { r := a }; } }\nstruct ref_holder { const ref i32 r;", false);
    expect_body_counts("ref point[1] r = { part };", true);
}

TEST(constant_method_check, variable_of_a_foreach) {
    expect_body_counts("foreach (var x in sizes) { }", true);
    expect_body_counts("foreach (ref point x in parts) { }", true);
    expect_body_counts("foreach (const ref point x in parts) { }", false);
    expect_body_counts("foreach (i32 x in sizes) { x = 2; }", false);
    expect_body_counts("foreach (var x in list) { x = 2; }", false);
    expect_body_counts("foreach (var x in nodes) { x.n = 2; }", false);
    expect_body_counts("foreach (var x in text) { }", false);
}

TEST(constant_method_check, method_of_this_or_a_part) {
    expect_method_counts("func test() { set(); } func set() { a = 1; }", true, "`set`");
    expect_method_counts("func test() { this.set(); } func set() { a = 1; }", true, "`set`");
    expect_body_counts("part.set(1);", true, "`set`");
    expect_body_counts("parts[0].set(1);", true, "`set`");
    expect_body_counts("part.get();", false);
    //this refers to something else
    expect_body_counts("next.set();", false);
    expect_body_counts("nodes[0].set();", false);
}

TEST(constant_method_check, lambda_in_the_method) {
    expect_body_counts("var f := () { a = 1; };", true);
    expect_body_counts("var f := () { part.set(1); };", true, "`set`");
    expect_body_counts("var f := () { var g := () { a = 1; }; };", true);
    expect_body_counts("var f := [ref a]() { };", true);
    expect_body_counts("var f := [ref part]() { };", true);
    expect_body_counts("var f := [ref this]() { };", false);
    expect_body_counts("var f := () -> i32 { return a; };", false);
    expect_body_counts("var f := [a]() { a = 1; };", false);
    expect_body_counts("var f := [text, a]() { text = \"\"; };", false);
    //nothing in the struct can be changed through these
    expect_body_counts("var f := [ref other]() { other = 1; };", false);
    expect_body_counts("var f := [ref list]() { list[0] = 1; };", false);
    expect_body_counts("i32 b; var f := () { b = 1; };", false);
}

TEST(constant_method_check, code_that_is_never_executed) {
    expect_body_counts("return; a = 1;", true);
    expect_body_counts("if (false) { a = 1; }", true);
    expect_body_counts("u64 n = sizeof(a);", false);
}

//the way is the shortest one
TEST(constant_method_check, change_through_other_methods) {
    expect_method_counts("func test() { b(); } func b() { c(); } func c() { a = 1; }", true, "`b`, `c`");
    expect_method_counts("func test() { b(); } func b() { c(); } func c() { d(); } func d() { a = 1; }", true, "`b`, `c`, `d`");
    expect_method_counts("func test() { b(); c(); } func b() { c(); } func c() { a = 1; }", true, "`c`");
    expect_method_counts("func test() { a = 1; b(); } func b() { a = 1; }", true);
    //circles
    expect_method_counts("func test() { test(); }", false);
    expect_method_counts("func test() { b(); } func b() { test(); }", false);
    expect_method_counts("func test() { b(); } func b() { test(); c(); } func c() { b(); a = 1; }", true, "`b`, `c`");
}

TEST(constant_method_check, kinds_of_constants) {
    expect_constant_call("r.get(); p.get(); l.start.get(); list[0].get();", "");
    expect_constant_call("r.set();", error("4:3", "set"));
    expect_constant_call("p.set();", error("4:3", "set"));
    expect_constant_call("p[0].set();", error("4:6", "set"));
    expect_constant_call("const point q; q.set();", error("4:18", "set"));
    expect_constant_call("l.start.set();", error("4:9", "set"));
    expect_constant_call("l.points[1].set();", error("4:13", "set"));
    expect_constant_call("list[1].set();", error("4:9", "set"));
    expect_constant_call("const point[2] q; q[0].set();", error("4:24", "set"));
    expect_constant_call("m.fixed.set();", error("4:9", "set"));
    expect_constant_call("get_point(m.start).set();", error("4:20", "set"));
    expect_constant_call("(c ? r : get_point(r)).set();", error("4:24", "set"));
    expect_constant_call("foreach (const ref point q in items) { q.set(); }", error("4:42", "set"));
    expect_constant_call("var g := () { r.set(); };", error("4:17", "set"));

    //not a constant, or only a copy of one
    expect_constant_call("l.other.set(); m.start.set(); items[0].set(); point q = r; q.set(); copy_point(r).set();", "");
}

TEST(constant_method_check, every_call_is_an_error) {
    expect_constant_call("r.set(); r.set();\nr.set();", error("4:3", "set") + error("4:12", "set") + error("5:3", "set"));
}

TEST(constant_method_check, constructors_and_destructors) {
    //these can always change their struct
    expect_analysis_errors("struct s { i32 a; constructor(i32 n) { set(n); } destructor() { a = 0; } func set(i32 n) { a = n; } } func f() { const s x = s(1); }", "");
    expect_analysis_errors("struct p { i32 a; func set() { a = 1; } }\nstruct s { const p x;\nconstructor(p y) { x = y; x.set(); }\ndestructor() { x.set(); } }", error("3:29", "set") + error("4:18", "set"));
}

//the call is the mistake, so the method around it does not count
TEST(constant_method_check, constant_field_in_a_method) {
    expect_analysis_errors("struct p { i32 a; func set() { a = 1; } } struct s { const p x;\nfunc test() { x.set(); } }\nfunc f(const ref s v) { v.test(); }", error("2:17", "set"));
}

TEST(constant_method_check, module_level_statement) {
    const std::string point = "struct point { i32 x; func set() { x = 1; } }\n";
    expect_analysis_errors(point + "const point p;\np.set();", error("3:3", "set"));
    expect_analysis_errors(point + "module m {\nconst point p;\np.set(); }", error("4:3", "set"));

    analyzed_source source(shade::cstring(point + "const point p;\np.set();"));
    EXPECT_TRUE(source.context.get_program_structure().get_global_module()->has_errors);
}

TEST(constant_method_check, the_calling_function_is_marked) {
    analyzed_source source("struct point { i32 x; func set() { x = 1; } } func f(const ref point p) { p.set(); }");
    EXPECT_TRUE(source.get_function("f")->has_errors);
    EXPECT_FALSE(source.get_function("point::set")->has_errors);
}

TEST(constant_method_check, method_with_an_error) {
    expect_analysis_errors("struct point { i32 x; func set() -> i32 { x = 1; } }\nfunc f(const ref point p) { p.set(); }", "1:50 This function has a return type, so every path must end with `return` or `exit`.\n");
}

TEST(constant_method_check, generic_struct) {
    const std::string box = "struct node { i32 n; } struct box<T> { T value; func get() -> ref T { return value; } func count() -> i32 { return 1; } }\n";
    //whether the field is a part depends on the type
    expect_analysis_errors(box + "func f(const ref box<i32> b) { b.get(); b.count(); }", error("2:34", "get"));
    expect_analysis_errors("struct node { i32 n; } struct box<T> { T value; func get() -> ref T { return value; } }\nfunc f(const ref box<owned ref node> b) { b.get(); }", "");
}

//see /docs/language/types/simd.md#loading-and-storing
TEST(constant_method_check, simd_store) {
    const std::string buffer = "struct buffer { f32[8] items; simd128<f32> v; func write() { simd_store(items, 0, v); } func change() { v[0] = 1; } func read() -> f32 { return simd_sum(simd_load<simd128<f32>>(items, 0)) + v[0]; } }\n";
    expect_analysis_errors(buffer + "func f(const ref buffer b) { b.write(); b.change(); b.read(); }", error("2:32", "write") + error("2:43", "change"));
    //what is behind a dynamic array or a `ptr` is no part of the struct, as for an element that is assigned
    const std::string view = "struct view { f32[] items; ptr f32 start; func assign() { items[0] = 1; start[0] = 1; } func write(simd128<f32> v) { simd_store(items, 0, v); simd_store(start, 0, v); } }\n";
    expect_analysis_errors(view + "func f(const ref view a, simd128<f32> v) { a.assign(); a.write(v); }", "");
}

TEST(constant_method_check, error_in_generic_code) {
    const std::string point = "struct point { i32 x; func set() { x = 1; } } struct other { i32 x; func set() { } }\n";
    //the error is in the template, so it is not repeated for the instances
    expect_analysis_errors(point + "func f<T>(const ref point p, T t) { p.set(); }\nfunc g(ref point p) { f(p, 1); f(p, \"\"); }", error("2:39", "set"));

    //only one of the instances has the error
    expect_analysis_errors(point + "func f<T>(const ref T t) { t.set(); }\nfunc g(ref point p, ref other o) { f(p); f(o); }", "3:36 `f<point>` cannot be used: The method `set` changes the value that it is called on, and this is `const` (2:30).\n");
}

//see /docs/language/structs.md#methods-on-a-const-value
TEST(constant_method_check, examples_of_the_specification) {
    const std::string point = "struct point {\n    i32 x;\n\n    func get() -> i32 { return x; }\n    func move_by(i32 n) { x += n; }\n    func step() { move_by(1); }\n}\n";
    expect_analysis_errors(point + "func show(const ref point p) {\n    p.get();\n    p.move_by(1);\n    p.step();\n}", error("10:7", "move_by") + error("11:7", "step", "`move_by`"));
    expect_analysis_errors(point + "struct line {\n    point start;\n    point end;\n    func get_start() -> ref point { return start; }\n    func get_end() -> const ref point { return end; }\n}\nfunc draw(const ref line l) {\n    l.get_start();\n    l.get_end().get();\n}", error("15:7", "get_start"));
}

TEST(constant_method_check, no_crash_if_damaged) {
    expect_no_crash_if_damaged("struct p { i32 x; i32[2] y; func a() { x = 1; b(); } func b() { foreach (var z in y) { } var f := [ref x]() { x++; }; } func d() { } }\nfunc f(const ref p q, ref p r, bool c) { q.d(); (c ? r : r).a(); }");
}
