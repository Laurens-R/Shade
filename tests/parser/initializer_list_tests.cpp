//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <compiler/frontend/meta/variable_definition.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

namespace {
    constexpr std::string_view without_type = "The struct of this list is not known here. Write its name before the `{`.";
    constexpr std::string_view invalid_field = "Expected the name of a field, followed by `=`, `:=` or `<-` and a value.";
    constexpr std::string_view invalid_allocation = "`new` must be followed by a constructor call, an initializer list or the zero value of a struct.";
    constexpr std::string_view unknown_array = "The type of this array is not known here. Store it in a variable with a type first.";
    constexpr std::string_view declarations = "struct point { i32 x; i32 y = 5; } struct empty { } struct line { point from; point to; } struct file { i32 handle; constructor(i32 h) { } }";

    /// The statements of `f`, or all errors. The body is on line 2.
    std::string describe(const std::string_view code, const std::string_view body, const std::string_view signature = "()") {
        parsed_source source(shade::cstring((std::string(code) + "\nfunc f" + std::string(signature) + " {\n" + std::string(body) + " }").c_str()));
        return source.context.get_errors().empty() ? describe_function(source.get_function("f")) : source.describe_errors();
    }

    std::string error(const std::string_view position, const std::string_view message) {
        return std::string(position) + " " + std::string(message) + "\n";
    }
}

//see /docs/language/structs.md#creating-a-struct-value
TEST(initializer_lists, with_name) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"point { x = 1, y = 2 };", "point{(= x 1) (= y 2)}"},
        {"point { y = 2, x = 1 };", "point{(= y 2) (= x 1)}"},
        {"point { x = 1 };", "point{(= x 1)}"},
        {"empty { };", "empty{}"},
        {"point { x = 1 + 2 * 3 };", "point{(= x (+ 1 (* 2 3)))}"},
        {"point { x = 1 }.x;", "point{(= x 1)}.x"},
        {"point { x = 1 }.x + 2;", "(+ point{(= x 1)}.x 2)"},
        {"line { from = point { x = 1 }, to = point { x = 2 } };", "line{(= from point{(= x 1)}) (= to point{(= x 2)})}"},
        {"point p = point { x = 1 };", "(define p (= p point{(= x 1)}))"},
        {"var p = point { x = 1 };", "(define p (= p point{(= x 1)}))"},
        {"point p <- point { x = 1 };", "(define p (<- p point{(= x 1)}))"},
        {"ref point p := point { x = 1 };", "(define p (:= p point{(= x 1)}))"},
        //before a `{`, the name can only be that of a type
        {"point point = point { x = 1 };", "(define point (= point point{(= x 1)}))"},
        {"if (point { x = 1 }.x > 0) { }", "(if (> point{(= x 1)}.x 0) {})"},
        {"for (point p = { x = 1 }; p.x < 5; p.x += 1) { }", "(for (define p (= p point{(= x 1)})) (< p.x 5) (+= p.x 1) {})"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(declarations, body), expected);
    }

    EXPECT_EQ(describe("module m { struct point { i32 x; } }", "m::point { x = 1 };"), "point{(= x 1)}");
}

TEST(initializer_lists, types) {
    parsed_source source("module m { struct point { i32 x; const ref point next; } } func f(m::point p) { m::point { x = 1, next := p }; }");
    ASSERT_EQ(source.describe_errors(), "");

    const auto &list = source.get_function("f")->ast->at(0);
    ASSERT_EQ(list.type, shade::ast_node_types::initializer_list);
    EXPECT_EQ(describe_type_of(list), "m::point");
    ASSERT_EQ(list.get_argument_node_count(), 2);
    EXPECT_EQ(list.get_child_node_count(), 0);

    const auto &field = list.get_argument_node(1);
    ASSERT_EQ(field.type, shade::ast_node_types::assignment);
    EXPECT_EQ(field.value, ":=");
    EXPECT_EQ(field.get_child_node(0).type, shade::ast_node_types::variable_reference);
    EXPECT_EQ(field.get_child_node(0).value, "next");
    EXPECT_EQ(describe_type_of(field.get_child_node(0)), "const ref m::point");
    EXPECT_EQ(describe_type_of(list.get_argument_node(0).get_child_node(0)), "i32");
}

TEST(initializer_lists, type_from_context) {
    const std::string code = std::string(declarations) + " func draw(point p) { } func show(const ref point p, i32 x) { } func change(ref line l) { } struct shape { point center; constructor(point p, i32 size) { } func move(point to) { } }";

    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"point p = { x = 1, y = 2 };", "(define p (= p point{(= x 1) (= y 2)}))"},
        {"const point p = { x = 1 };", "(define p (= p point{(= x 1)}))"},
        {"const ref point p := { x = 1 };", "(define p (:= p point{(= x 1)}))"},
        {"point p <- { x = 1 };", "(define p (<- p point{(= x 1)}))"},
        {"point p = ({ x = 1 });", "(define p (= p point{(= x 1)}))"},
        {"empty e = { };", "(define e (= e empty{}))"},
        {"point p; p = { x = 1 };", "(define p) (= p point{(= x 1)})"},
        {"line l = { from = { x = 1 }, to = { x = 2, y = 3 } };", "(define l (= l line{(= from point{(= x 1)}) (= to point{(= x 2) (= y 3)})}))"},
        {"line l; l.from = { x = 1 };", "(define l) (= l.from point{(= x 1)})"},
        {"draw({ x = 1 });", "draw[point{(= x 1)}]"},
        {"draw(<- { x = 1 });", "draw[(<- point{(= x 1)})]"},
        {"show({ x = 1 }, 2);", "show[point{(= x 1)} 2]"},
        {"change({ from = { x = 1 }, to = { x = 2 } });", "change[line{(= from point{(= x 1)}) (= to point{(= x 2)})}]"},
        {"shape({ x = 1 }, 2);", "shape[point{(= x 1)} 2]"},
        {"shape({ x = 1 }, 2).move({ x = 3 });", "shape[point{(= x 1)} 2].move[point{(= x 3)}]"},
        {"ref func(point) action := draw; action({ x = 1 });", "(define action (:= action draw)) (call action point{(= x 1)})"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(code, body), expected);
    }

    EXPECT_EQ(describe(declarations, "return { x = 1 };", "() -> point"), "(return point{(= x 1)})");
}

TEST(initializer_lists, type_from_context_in_module) {
    parsed_source source("struct point { i32 x; } point p = { x = 1 }; p = { x = 2 };");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_module(source.get_module("")), "(define p (= p point{(= x 1)})) (= p point{(= x 2)})");
}

TEST(initializer_lists, type_is_not_known) {
    for (const auto &[body, position] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"var p = { x = 1 };", "3:9"},
        {"var p := { x = 1 };", "3:10"},
        {"({ x = 1 });", "3:2"},
        {"({ x = 1 }).x;", "3:2"},
        {"if ({ x = 1 }) { }", "3:5"},
        {"i32 a = { x = 1 } + 1;", "3:9"},
        {"bool a = !{ x = 1 };", "3:11"},
        {"bool a = { x = 1 } == null;", "3:10"},
        {"i32 a = i32({ x = 1 });", "3:13"},
        {"i32[2] a; a[{ x = 1 }];", "3:13"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(declarations, body), error(position, without_type));
    }
}

TEST(initializer_lists, operators) {
    const std::string code = "struct node { i32 value; ref node parent; owned ref node next; }";
    const std::string signature = "(ref node root, owned ref node rest)";

    EXPECT_EQ(describe(code, "node n = { value = 1, parent := root, next <- rest };", signature), "(define n (= n node{(= value 1) (:= parent root) (<- next rest)}))");
    EXPECT_EQ(describe(code, "node n = { value <- 1, parent := null, next := null };", signature), "(define n (= n node{(<- value 1) (:= parent null) (:= next null)}))");

    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"node n = { value := 1, parent := root, next <- rest };", error("3:18", "The address of a `i32` cannot change. Use `=` to change the value.")},
        {"node n = { value = 1, parent = root, next <- rest };", error("3:30", "A declaration with the type `ref node` needs an address. Use `:=` instead of `=`.")},
        {"node n = { value = 1, parent := root, next := rest };", error("3:44", "The type `owned ref node` needs `:=` for `null` and `new`, and `<-` for every other value.")},
        {"node n = { value += 1, parent := root, next <- rest };", error("3:12", invalid_field)}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(code, body, signature), expected);
    }
}

TEST(initializer_lists, invalid_fields) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"point p = { x = 1, z = 2 };", error("3:20", "The struct `point` has no field `z`.")},
        {"point p = { x = 1, x = 2 };", error("3:20", "The field `x` is in this list more than once.")},
        {"point p = { y = 1 };", error("3:11", "The field `x` of `point` has no default value, so it must be in this list.")},
        {"point { };", error("3:1", "The field `x` of `point` has no default value, so it must be in this list.")},
        {"file a = { handle = 1 };", error("3:10", "The type `file` has a constructor, so it cannot be created with an initializer list.")},
        {"file { handle = 1 };", error("3:1", "The type `file` has a constructor, so it cannot be created with an initializer list.")},
        {"i32 a = { x = 1 };", error("3:9", "Only a struct can be created with an initializer list, and `i32` is not one.")},
        {"i32 { x = 1 };", error("3:1", "Only a struct can be created with an initializer list, and `i32` is not one.")},
        {"point[2] a = { x = 1 };", error("3:14", "Only a struct can be created with an initializer list, and `point[2]` is not one.")},
        {"missing { x = 1 };", error("3:1", "Could not parse expression. Unknown token found.")},
        {"point { x = 1, };", error("3:16", invalid_field)},
        {"point { x = 1,, y = 2 };", error("3:15", invalid_field)},
        {"point { 1, 2 };", error("3:9", invalid_field) + error("3:12", invalid_field)},
        {"point { x };", error("3:9", invalid_field)},
        {"point { this.x = 1 };", error("3:9", invalid_field)},
        {"point { x = };", error("3:13", "Expected an expression.")},
        {"point { x = y = 1 };", error("3:15", "An assignment has no value, so it cannot be used inside an expression.")},
        //the rest of the list is still checked
        {"line { from = { z = 1 }, to = { x = 1, x = 2 } };", error("3:17", "The struct `point` has no field `z`.") + error("3:40", "The field `x` is in this list more than once.")}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(declarations, body), expected);
    }
}

TEST(initializer_lists, constant_fields) {
    const std::string code = "struct circle { const f64 radius; const i32 color = 1; const ref circle parent := null; }";

    EXPECT_EQ(describe(code, "circle c = { radius = 1.5 };"), "(define c (= c circle{(= radius 1.5)}))");
    EXPECT_EQ(describe(code, "circle c = { radius = 1.5, color = 2, parent := null };"), "(define c (= c circle{(= radius 1.5) (= color 2) (:= parent null)}))");
    EXPECT_EQ(describe(code, "circle c = { radius = 1.5 }; c.color = 2;"), error("3:38", "This is `const`, or a part of something that is, so it cannot be changed."));
}

TEST(initializer_lists, private_fields) {
    const std::string code = "struct box { i32 x; private i32 y = 1; func copy() -> box { return { x = 1, y = 2 }; } }";

    EXPECT_EQ(describe(code, "box b = { x = 1 };"), "(define b (= b box{(= x 1)}))");
    EXPECT_EQ(describe(code, "box b = { x = 1, y = 2 };"), error("3:18", "This member is private, so it can only be used in the methods of its struct."));
    EXPECT_EQ(describe("module m { private struct a { } }", "m::a { };"), error("3:1", "`m::a` is private, so it can only be used inside the module `m`."));
}

//an error in the declaration of a field must not give a second one where the struct is created
TEST(initializer_lists, field_with_error) {
    expect_errors("struct a { missing x; i32 y = missing; }\nfunc f() { a b = { x = 1 }; a c = { x = { z = 1 } }; }", parsed_source("struct a { missing x; i32 y = missing; }").describe_errors());
}

//see /docs/language/functions.md#overloading
TEST(initializer_lists, overloads) {
    const std::string code = "struct point { i32 x; i32 y = 0; } struct size { i32 width; i32 height; } struct pair { i32 x; i32 z; } struct file { i32 x; constructor(i32 h) { } }";
    const auto describe_choice = [&code](const std::string_view functions, const std::string_view call) {
        parsed_source source(shade::cstring((code + functions.data() + "\nfunc f() { " + call.data() + " }").c_str()));
        return source.context.get_errors().empty() ? describe_signature(source.get_function("f")->ast->at(0).related_function_definition) + " " + describe_function(source.get_function("f")) : source.describe_errors();
    };
    const std::string functions = " func draw(i32 a) { } func draw(point a) { } func draw(const ref size a) { } func draw(file a) { }";

    EXPECT_EQ(describe_choice(functions, "draw({ x = 1, y = 2 });"), "(point a) draw[point{(= x 1) (= y 2)}]");
    EXPECT_EQ(describe_choice(functions, "draw({ x = 1 });"), "(point a) draw[point{(= x 1)}]");
    EXPECT_EQ(describe_choice(functions, "draw({ height = 1, width = 2 });"), "(const ref size a) draw[size{(= height 1) (= width 2)}]");
    EXPECT_EQ(describe_choice(functions, "draw(<- { x = 1 });"), "(point a) draw[(<- point{(= x 1)})]");
    EXPECT_EQ(describe_choice(functions, "draw(size { height = 1, width = 2 });"), "(const ref size a) draw[size{(= height 1) (= width 2)}]");

    EXPECT_EQ(describe_choice(functions, "draw({ width = 1 });"), error("2:12", "None of the functions with this name accepts these arguments."));
    EXPECT_EQ(describe_choice(functions, "draw({ });"), error("2:12", "None of the functions with this name accepts these arguments."));
    EXPECT_EQ(describe_choice(" struct other { i32 x; } func draw(point a) { } func draw(other a) { }", "draw({ x = 1 });"), error("2:12", "Several functions with this name match these arguments equally well."));
    EXPECT_EQ(describe_choice(" struct other { i32 x; } func draw(point a) { } func draw(other a) { }", "draw(other { x = 1 });"), "(other a) draw[other{(= x 1)}]");
}

//see /docs/language/generics/creating-structs.md#creating-a-generic-struct
TEST(initializer_lists, generic_structs) {
    const std::string code = "struct cell<T> { T value; i32 count = 1; } struct pair<T, U> { T first; U second; } struct items<T> { ref T first; } struct box<T> { T value; constructor(T v) { } }";
    const std::string signature = "(i32 a, ref i32 r, const i32 c)";
    const auto describe_result = [&](const std::string_view body) {
        parsed_source source(shade::cstring((code + "\nfunc f" + signature + " {\n" + body.data() + " }").c_str()));

        if (!source.context.get_errors().empty()) {
            return source.describe_errors();
        }

        const auto &node = source.get_function("f")->ast->at(0);
        return describe_type_of(node) + " " + describe_type_of(node.get_argument_node(0).get_child_node(0));
    };

    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"cell { value = 5 };", "cell<i64> i64"},
        {"cell { value = a };", "cell<i32> i32"},
        {"cell { value = r };", "cell<i32> i32"},
        {"cell { value = c };", "cell<i32> i32"},
        {"cell { value <- a };", "cell<i32> i32"},
        {"cell { value <- r };", "cell<ref i32> ref i32"},
        {"cell { value := a };", "cell<ref i32> ref i32"},
        {"cell { value := c };", "cell<const ref i32> const ref i32"},
        {"cell<u8> { value = 5 };", "cell<u8> u8"},
        {"cell<ref i32> { value := a };", "cell<ref i32> ref i32"},
        {"pair { second = \"a\", first = 1.5 };", "pair<f64, string> string"},
        {"items { first := a };", "items<i32> ref i32"},
        {"items { first := c };", "items<const i32> const ref i32"},
        {"cell { value = cell { value = a } };", "cell<cell<i32>> cell<i32>"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe_result(body), expected);
    }

    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"cell { count = 1 };", error("3:1", "The field `value` of `cell` has no default value, so it must be in this list.")},
        {"cell { value := null };", error("3:1", "The generic argument `T` cannot be derived from this call.")},
        {"cell { value = { x = 1 } };", error("3:1", "The generic argument `T` cannot be derived from this call.")},
        {"cell { value := 99999999999999999999 };", error("3:17", "This number does not fit in the type `i64`.")},
        {"cell<ref i32> { value = a };", error("3:23", "A declaration with the type `ref i32` needs an address. Use `:=` instead of `=`.")},
        {"box { value = 1 };", error("3:1", "The type `box` has a constructor, so it cannot be created with an initializer list.")}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe_result(body), expected);
    }

    EXPECT_EQ(describe(code, "cell<i32> a = { value = 5 };"), "(define a (= a cell<i32>{(= value 5)}))");
    EXPECT_EQ(describe(code + " func show<T>(T x) { } func same<T>(T a, T b) { } func open<T>(cell<T> x) { }", "cell<i32> a; same(a, { value = 1 }); show<cell<u8>>({ value = 1 }); open<u8>({ value = 1 });"),
              "(define a) same[a cell<i32>{(= value 1)}] show[cell<u8>{(= value 1)}] open[cell<u8>{(= value 1)}]");
    EXPECT_EQ(describe(code + " func show<T>(T x) { }", "show({ value = 1 });"), error("3:1", "The generic argument `T` cannot be derived from this call."));
}

TEST(initializer_lists, in_generic_code) {
    parsed_source source(R"(
        struct point { i32 x; }
        struct cell<T> { T value; }
        func make<T>(T v) -> cell<T> { cell<T> a = { value <- v }; T b = T { x = 1 }; var c = cell { value <- v }; return { value <- v }; }
        func f(point p) { make(p); }
    )");
    ASSERT_EQ(source.describe_errors(), "");

    const auto *function = source.get_function("make<point>");
    EXPECT_EQ(describe_function(function), "(define a (= a cell<point>{(<- value v)})) (define b (= b point{(= x 1)})) (define c (= c cell<point>{(<- value v)})) (return cell<point>{(<- value v)})");
    EXPECT_EQ(describe_type(function->variables.at(2).type_declaration), "cell<point>");

    //a list keeps the type that its place gives it, also in a method of a generic struct
    parsed_source methods(R"(
        struct cell<T> { T value; u64 count = 0; func copy() -> cell<T> { return { value = value, count <- 18446744073709551615 }; } func put(cell<T> other) { } func reset() { put({ value <- value }); this.put({ value = T() }); } }
        func f() { cell<i32> a = { value = 1 }; a.copy().put({ value = 2 }); a.reset(); }
    )");
    ASSERT_EQ(methods.describe_errors(), "");
    EXPECT_EQ(describe_function(methods.get_function("f")), "(define a (= a cell<i32>{(= value 1)})) a.copy[].put[cell<i32>{(= value 2)}] a.reset[]");
    EXPECT_EQ(describe_function(methods.get_function("cell<i32>::copy")), "(return cell<i32>{(= value value) (<- count 18446744073709551615)})");
    EXPECT_EQ(describe_function(methods.get_function("cell<i32>::reset")), "put[cell<i32>{(<- value value)}] this.put[cell<i32>{(= value i32())}]");

    //which function is called is only known in the instance, and so is the struct
    parsed_source calls(R"(
        struct point { i32 x; func move(point to) { } }
        func draw(point p, i32 a) { }
        func draw(point p, string a) { }
        func run<T>(T v, point p) { draw({ x = 1 }, v); p.move({ x = 2 }); }
        func go<T>(T v) { v.move({ x = 3 }); }
        func f(point p) { run(5, p); go(p); }
    )");
    ASSERT_EQ(calls.describe_errors(), "");
    EXPECT_EQ(describe_function(calls.get_function("run<i64>")), "draw[point{(= x 1)} v] p.move[point{(= x 2)}]");
    EXPECT_EQ(describe_function(calls.get_function("go<point>")), "v.move[point{(= x 3)}]");

    //the names of the fields do not depend on the argument
    expect_errors("struct cell<T> { T value; }\nfunc make<T>(T v) { cell<T> a = { other = v }; }", "2:35 The struct `cell<T>` has no field `other`.\n");
    expect_errors("func make<T>() { T a = T { x = 1 }; }\nfunc f() { make<i32>(); }", "2:12 `make<i32>` cannot be used: Only a struct can be created with an initializer list, and `i32` is not one (1:24).\n");
    expect_errors("func make<T>() { T a = { x = 1 }; }\nfunc f() { make<i32>(); }", "2:12 `make<i32>` cannot be used: Only a struct can be created with an initializer list, and `i32` is not one (1:24).\n");
}

//see /docs/language/types/arrays.md#arrays
TEST(array_lists, type_from_context) {
    const std::string code = std::string(declarations) + " struct grid { owned i32[] cells; constructor(i32[2] c) { } func fill(i32[] values) { } } struct row { i32[2] cells; owned point[] points; } func show(i32[] a) { } func read(const i32[] a) { }";

    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"i32[3] a = { 1, 2, 3 };", "(define a (= a i32[3]{1 2 3}))"},
        {"owned i32[] a := { 1, 2, 3 };", "(define a (:= a owned i32[]{1 2 3}))"},
        {"owned i32[] a := { 1 };", "(define a (:= a owned i32[]{1}))"},
        {"owned i32[] a := { };", "(define a (:= a owned i32[]{}))"},
        {"owned const i32[] a := { 1 };", "(define a (:= a owned const i32[]{1}))"},
        {"owned i32[] a <- { 1, 2 };", "(define a (<- a owned i32[]{1 2}))"},
        {"owned i32[] a := ({ 1, 2 });", "(define a (:= a owned i32[]{1 2}))"},
        {"i32[] a; a = { 1, 2 };", "(define a) (= a i32[]{1 2})"},
        {"i32 x; owned i32[] a := { x + 1, i32(x), (x) };", "(define x) (define a (:= a owned i32[]{(+ x 1) i32(x) x}))"},
        {"owned string[] a := { \"a\", null };", "(define a (:= a owned string[]{\"a\" null}))"},
        {"owned i32[2][] a = { { 1, 2 }, { } };", "(define a (= a owned i32[2][]{owned i32[]{1 2} owned i32[]{}}))"},
        {"i32[][2] a; a[0] = { 1, 2 };", "(define a) (= (at a 0) i32[2]{1 2})"},
        {"owned point[] a := { { x = 1 }, point { x = 2 } };", "(define a (:= a owned point[]{point{(= x 1)} point{(= x 2)}}))"},
        {"owned file[] a := { file(1) };", "(define a (:= a owned file[]{file[1]}))"},
        {"owned empty[] a := { { } };", "(define a (:= a owned empty[]{empty{}}))"},
        {"row r = { cells = { 1, 2 }, points := { { x = 1 } } };", "(define r (= r row{(= cells i32[2]{1 2}) (:= points owned point[]{point{(= x 1)}})}))"},
        {"show({ 1, 2 });", "show[i32[]{1 2}]"},
        {"show({ });", "show[i32[]{}]"},
        {"show(<- { 1 });", "show[(<- i32[]{1})]"},
        {"read({ 1, 2 });", "read[const i32[]{1 2}]"},
        {"grid({ 1, 2 }).fill({ 3 });", "grid[i32[2]{1 2}].fill[i32[]{3}]"},
        {"ref func(i32[]) action := show; action({ 1 });", "(define action (:= action show)) (call action i32[]{1})"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(code, body), expected);
    }

    EXPECT_EQ(describe("", "return { 1, 2 };", "() -> owned i32[]"), "(return owned i32[]{1 2})");
}

TEST(array_lists, type_from_context_in_module) {
    parsed_source source("owned i32[] a := { 1, 2 }; a = { 3 };");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_module(source.get_module("")), "(define a (:= a owned i32[]{1 2})) (= a owned i32[]{3})");
}

TEST(array_lists, nodes) {
    parsed_source source("func f(i32 x) { owned i32[] a := { 1, x }; owned i32[] b := { }; }");
    ASSERT_EQ(source.describe_errors(), "");

    for (const auto &[index, element_count] : std::vector<std::pair<size_t, size_t>>{{0, 2}, {1, 0}}) {
        const auto &list = source.get_function("f")->ast->at(index).get_child_node(0).get_child_node(1);
        EXPECT_EQ(list.type, shade::ast_node_types::array_list);
        EXPECT_EQ(describe_type_of(list), "owned i32[]");
        EXPECT_TRUE(list.value.is_empty());
        EXPECT_EQ(list.get_argument_node_count(), element_count);
        EXPECT_EQ(list.get_child_node_count(), 0);
    }
}

TEST(array_lists, type_is_not_known) {
    for (const auto &[body, position] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"var a = { 1, 2 };", "3:9"},
        {"var a := { 1, 2 };", "3:10"},
        {"({ 1, 2 });", "3:2"},
        {"({ 1, 2 })[0];", "3:2"},
        {"if ({ 1 }) { }", "3:5"},
        {"i32 a = { 1 } + 1;", "3:9"},
        {"bool a = { 1 } == null;", "3:10"},
        {"i32 a = i32({ 1 });", "3:13"},
        {"i32[2] a; a[{ 1 }];", "3:13"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(declarations, body), error(position, unknown_array));
    }
}

TEST(array_lists, invalid_lists) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"i32[3] a = { 1, 2 };", error("3:12", "The number of elements in this list is 2, which is not the size of `i32[3]`.")},
        {"i32[1] a = { 1, 2 };", error("3:12", "The number of elements in this list is 2, which is not the size of `i32[1]`.")},
        {"i32[3] a = { };", error("3:12", "The number of elements in this list is 0, which is not the size of `i32[3]`.")},
        {"i32[2][2] a = { { 1, 2 }, { 3 } };", error("3:27", "The number of elements in this list is 1, which is not the size of `i32[2]`.")},
        {"i32 a = { 1 };", error("3:9", "Only an array can be created from a list of elements, and `i32` is not one.")},
        {"point a = { 1, 2 };", error("3:11", "Only an array can be created from a list of elements, and `point` is not one.")},
        {"owned i32[] a := { { 1 } };", error("3:20", "Only an array can be created from a list of elements, and `i32` is not one.")},
        {"owned i32[] a := { 1, 2, };", error("3:26", "Expected an expression.")},
        {"owned i32[] a := { 1,, 2 };", error("3:22", "Expected an expression.")},
        {"owned i32[] a := { 1, x = 2 };", error("3:25", "An assignment has no value, so it cannot be used inside an expression.")},
        {"owned i32[] a := { x = 2, 1 };", error("3:27", invalid_field)},
        {"owned i32[] a := { 1, missing };", error("3:23", "Could not parse expression. Unknown token found.")},
        {"owned empty[] a := { new empty() };", error("3:22", "An object that is created with `new` needs an owner, so it can only go to an `owned ref`, with `:=` or `<-`.")},
        {"owned ref i32[] a := new { 1, 2 };", error("3:22", invalid_allocation)},
        {"owned ref i32[] a := new { };", error("3:26", "Only a struct can be created with an initializer list, and `owned ref i32[]` is not one.")}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(declarations, body), expected);
    }
}

//see /docs/language/functions.md#overloading
TEST(array_lists, overloads) {
    const auto get_chosen = [](const std::string_view functions, const std::string_view body) {
        parsed_source source(shade::cstring((std::string(declarations) + std::string(functions) + "\nfunc f() {\n" + std::string(body) + " }").c_str()));

        if (!source.context.get_errors().empty()) {
            return source.describe_errors();
        }

        return describe_signature(source.get_function("f")->ast->at(0).related_function_definition);
    };
    const auto ambiguous = error("3:1", "Several functions with this name match these arguments equally well.");
    const auto no_match = error("3:1", "None of the functions with this name accepts these arguments.");

    for (const auto &[functions, body, expected] : std::vector<std::tuple<std::string_view, std::string_view, std::string>>{
        {"func g(i32[] a) { } func g(string[] a) { }", "g({ 1, 2 });", "(i32[] a)"},
        {"func g(i32[] a) { } func g(i64[] a) { }", "g({ 1, 2 });", "(i64[] a)"},
        //the worst element counts
        {"func g(i32[] a) { } func g(string[] a) { }", "g({ 1, \"a\" });", "(string[] a)"},
        {"func g(i32[] a) { } func g(string[] a) { }", "g({ \"a\", null });", "(string[] a)"},
        {"func g(i32[2] a) { } func g(i32[3] a) { }", "g({ 1, 2 });", "(i32[2] a)"},
        {"func g(i32[] a) { } func g(i32[3] a) { }", "g({ 1, 2 });", "(i32[] a)"},
        {"func g(i32[] a) { } func g(i32[3] a) { }", "g({ 1, 2, 3 });", ambiguous},
        {"func g(i32[] a) { } func g(string[] a) { }", "g({ });", ambiguous},
        {"func g(i32[] a) { } func g(empty a) { }", "g({ });", ambiguous},
        {"func g(i32[] a) { } func g(point a) { }", "g({ });", "(i32[] a)"},
        {"func g(i32[] a) { } func g(point a) { }", "g({ x = 1 });", "(point a)"},
        {"func g(i32[] a) { } func g(i32 a) { }", "g({ 1 });", "(i32[] a)"},
        {"func g(i32[][] a) { } func g(i32[] a) { }", "g({ { 1 }, { } });", "(i32[][] a)"},
        {"func g(point[] a) { } func g(i32[] a) { }", "g({ { x = 1 } });", "(point[] a)"},
        //the list is a temporary value
        {"func g(ref i32[] a) { } func g(string a) { }", "g({ 1 });", no_match},
        {"func g(const ref i32[] a) { } func g(string a) { }", "g({ 1 });", "(const ref i32[] a)"},
        //an integer literal is a raw address for a `ptr`
        {"func g(const ptr i32[] a) { } func g(string a) { }", "g({ 1 });", "(const ptr i32[] a)"},
        {"func g(owned i32[] a) { } func g(string a) { }", "g({ 1 });", "(owned i32[] a)"},
        {"func g(owned ref point[] a) { } func g(string a) { }", "g({ new point { x = 1 } });", "(owned ref point[] a)"},
        {"func g(owned ref point[] a) { } func g(string a) { }", "g({ point { x = 1 } });", no_match}
    }) {
        SCOPED_TRACE(functions);
        SCOPED_TRACE(body);
        EXPECT_EQ(get_chosen(functions, body), expected);
    }
}

//see /docs/compiler/type-checker.md#array-lists
TEST(array_lists, generic_code) {
    EXPECT_EQ(describe("func add<T>(T[] items, T x) { }", "i32[] n; add(n, 5); add<i32>({ 1, 2 }, 5);"), "(define n) add[n 5] add[i32[]{1 2} 5]");
    EXPECT_EQ(describe("func first<T>(T[] items) { }", "first({ 1, 2 });"), error("3:1", "The generic argument `T` cannot be derived from this call."));

    parsed_source source("func g(i32[] a) { } func g(string[] a) { } func make<T>(T x) { owned T[] a := { x, x }; T b = { 1 }; g({ x }); }");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("make")), "(define a (:= a owned T[]{x x})) (define b (= b {1})) g[{x}]");

    //the number of elements does not depend on `T`
    expect_errors("func g(i32[2] a) { } func g(string a) { } func make<T>(T x) { g({ x }); }", error("1:63", "None of the functions with this name accepts these arguments."));
}

namespace {
    /// The default value of a field of a struct, with its type.
    std::string describe_default_value(parsed_source &source, const std::string_view path, const std::string_view name) {
        const auto *const type = source.context.get_program_structure().get_type_definition(path);

        if (type == nullptr) {
            return "<no struct>";
        }

        const auto field = std::ranges::find(type->fields, name, [](const shade::variable_definition &definition) { return std::string_view(definition.name.to_c_string()); });
        return field == type->fields.end() || field->variable_expression == nullptr ? "<no default value>" : describe_node(*field->variable_expression);
    }
}

//see /docs/language/functions.md#default-values
TEST(lists_as_default_value, fields) {
    //a struct can be used before it is defined
    parsed_source source(R"(
        struct shape {
            i32[2] size = { 10, -2 * 3 };
            owned i32[] none := { };
            owned string[] names := { "a", null };
            point start = { x = 1 };
            m::point end = m::point { z = 2 };
            owned point[] points := { { x = 1 }, point { x = 2, y = 3 } };
            owned i32[2][] rows = { { 1 }, { } };
            const ref point origin := { x = 0 };
            empty e = { };
        }
        struct point { i32 x; i32 y = 5; }
        struct empty { }
        module m { struct point { i32 z; } struct line { point from = { z = 1 }; point to = point { z = 2 }; } }
    )");
    ASSERT_EQ(source.describe_errors(), "");

    for (const auto &[name, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"size", "i32[2]{10 (* (- 2) 3)}"},
        {"none", "owned i32[]{}"},
        {"names", "owned string[]{\"a\" null}"},
        {"start", "point{(= x 1)}"},
        {"end", "point{(= z 2)}"},
        {"points", "owned point[]{point{(= x 1)} point{(= x 2) (= y 3)}}"},
        {"rows", "owned i32[2][]{owned i32[]{1} owned i32[]{}}"},
        {"origin", "point{(= x 0)}"},
        {"e", "empty{}"}
    }) {
        SCOPED_TRACE(name);
        EXPECT_EQ(describe_default_value(source, "shape", name), expected);
    }

    EXPECT_EQ(describe_default_value(source, "m::line", "from"), "point{(= z 1)}");
    EXPECT_EQ(describe_default_value(source, "m::line", "to"), "point{(= z 2)}");
}

TEST(lists_as_default_value, parameters) {
    const std::string code = "func g(i32[] a := { 1, 2 }, point p = { x = 1 }, const ref point r := point { x = 2 }, i32 c = 3) { } struct box { func get(point[] p := { { x = 1 } }) { } constructor(i32[1] a = { 4 }) { } } struct point { i32 x; i32 y = 5; }";
    parsed_source source((code + " func f(box b) { g(); g({ 3 }); b.get(); box(); }").c_str());
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_signature(source.get_function("g")), "(i32[] a = i32[]{1 2}, point p = point{(= x 1)}, const ref point r = point{(= x 2)}, i32 c = 3)");
    EXPECT_EQ(describe_signature(source.get_function("box::get")), "(point[] p = point[]{point{(= x 1)}})");
    EXPECT_EQ(describe_signature(source.get_function("box::constructor")), "(i32[1] a = i32[1]{4})");
    EXPECT_EQ(describe_function(source.get_function("f")), "g[] g[i32[]{3}] b.get[] box[]");

    //leaving out the argument is still worse than a function that does not need it
    expect_errors("func g(i32[] a := { 1 }) { } func g() { } func f() { g(); }", "");
}

TEST(lists_as_default_value, errors) {
    constexpr std::string_view not_constant = "Expected a constant expression. Only literals, constants, `sizeof`, enum values, integer conversions and calculations with them can be used.";
    const std::string types = " struct point { i32 x; i32 y = 5; } struct file { constructor(i32 h) { } } struct cell<T> { T value; }";

    for (const auto &[declaration, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"i32[2] a = { 1 }", error("2:12", "The number of elements in this list is 1, which is not the size of `i32[2]`.")},
        {"i32 a = { 1 }", error("2:9", "Only an array can be created from a list of elements, and `i32` is not one.")},
        {"point a = { y = 1 }", error("2:11", "The field `x` of `point` has no default value, so it must be in this list.")},
        {"point a = { x = 1, z = 1 }", error("2:20", "The struct `point` has no field `z`.")},
        {"file a = { h = 1 }", error("2:10", "The type `file` has a constructor, so it cannot be created with an initializer list.")},
        {"point a := { x = 1 }", error("2:9", "The address of a `point` cannot change. Use `=` to change the value.")},
        {"ref point a = { x = 1 }", error("2:13", "A declaration with the type `ref point` needs an address. Use `:=` instead of `=`.")},
        {"cell<file> a = { value = file(1) }", error("2:26", not_constant)},
        {"owned i32[] a := { 1, b }", error("2:23", not_constant)},
        {"owned i32[] a := { g() }", error("2:20", not_constant)},
        {"point a = { x = b }", error("2:17", not_constant)},
        {"point a = { x = 1 }.x", error("2:21", not_constant)},
        {"owned ref point a := new { x = 1 }", error("2:22", not_constant)},
        {"owned ref point a := new point { x = 1 }", error("2:22", not_constant)},
        {"missing a = { x = 1 }", error("2:1", "Expected a type and a name, but this is not a known type.")},
        {"point a = missing { x = 1 }", error("2:11", "Could not parse expression. Unknown token found.")}
    }) {
        SCOPED_TRACE(declaration);
        EXPECT_EQ(parsed_source(shade::cstring(("struct s {\n" + std::string(declaration) + "; }" + types).c_str())).describe_errors(), expected);
        EXPECT_EQ(parsed_source(shade::cstring(("func g(\n" + std::string(declaration) + ") { }" + types).c_str())).describe_errors(), expected);
    }

    parsed_source source("func g(i32[2] a = { 1 }) { } struct s { i32[2] a = { 1 }; }");
    EXPECT_FALSE(source.get_function("g")->is_signature_valid);
    EXPECT_EQ(describe_signature(source.get_function("g")), "(i32[2] a = <error>)");
    EXPECT_EQ(describe_default_value(source, "s", "a"), "<error>");
}

//a list in a struct is inside that struct, so it can use its private fields
TEST(lists_as_default_value, private_fields) {
    const std::string message = "This member is private, so it can only be used in the methods of its struct.";

    expect_errors("struct s { private i32 x = 1; owned s[] a := { { x = 2, a := { } } }; func g(s b = { x = 1 }) { } }", "");
    expect_errors("struct s { private i32 x = 1; }\nstruct t { s a = { x = 2 }; }", error("2:20", message));
    expect_errors("struct s { private i32 x = 1; }\nfunc g(s a = { x = 2 }) { }", error("2:16", message));
    expect_errors("module m { private struct a { } }\nstruct t { owned m::a[] b := { m::a { } }; }", error("2:18", "`m::a` is private, so it can only be used inside the module `m`.") + error("2:32", "`m::a` is private, so it can only be used inside the module `m`."));
}

TEST(lists_as_default_value, generic_code) {
    parsed_source source(R"(
        struct box<T> { T value; owned T[] items := { }; cell<T> first = { count = 2 }; owned cell<i8>[] others := { cell<i8> { count = 3 } }; func get(T[] a := { }, cell<T> b = { count = 4 }) { } }
        struct cell<T> { owned T[] value := { }; i32 count; }
        func make<T>(T x, owned T[2][] a = { { }, { } }) { }
        func f(box<i32> a, box<string> b) { a.get(); make(1); make("a"); }
    )");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_default_value(source, "box<i32>", "items"), "owned i32[]{}");
    EXPECT_EQ(describe_default_value(source, "box<string>", "items"), "owned string[]{}");
    EXPECT_EQ(describe_default_value(source, "box<i32>", "first"), "cell<i32>{(= count 2)}");
    EXPECT_EQ(describe_default_value(source, "box<i32>", "others"), "owned cell<i8>[]{cell<i8>{(= count 3)}}");
    EXPECT_EQ(describe_default_value(source, "cell<string>", "value"), "owned string[]{}");
    EXPECT_EQ(describe_signature(source.get_function("box<i32>::get")), "(i32[] a = i32[]{}, cell<i32> b = cell<i32>{(= count 4)})");
    EXPECT_EQ(describe_signature(source.get_function("make<string>")), "(string x, owned string[2][] a = owned string[2][]{owned string[]{} owned string[]{}})");

    //the type of the list is only known in the instance
    const std::string code = "struct point { i32 x; } struct box<T> { T a = { x = 1 }; }\n";
    expect_errors(code + "func f(box<point> a) { }", "");
    expect_errors(code + "func f(box<i32> a) { }", "2:8 `box<i32>` cannot be used: Only a struct can be created with an initializer list, and `i32` is not one (1:47).\n");
    expect_errors("struct point { i32 x; } func g<T>(T x, T a = { x = 1 }) { }\nfunc f(point p) { g(p); g(5); }", "2:25 `g<i64>` cannot be used: Only a struct can be created with an initializer list, and `i64` is not one (1:46).\n");

    //an error in the template is not repeated
    expect_errors("struct box<T> { T[2] a = { 1 }; }\nfunc f(box<i32> a, box<i64> b) { }", "1:26 The number of elements in this list is 1, which is not the size of `T[2]`.\n");
}

//see /docs/language/structs.md#fields
TEST(lists_as_default_value, infinite_values) {
    const std::string infinite = "This default value would be infinite, because the values in it need the same default value again.";

    expect_errors("struct node {\nowned node[] next := { { } }; }", error("2:22", infinite));
    expect_errors("struct node {\nowned node[] next := { { next := { } }, node { } }; }", error("2:22", infinite));
    expect_errors("struct node {\nref node next := { }; }", error("2:18", infinite));
    expect_errors("struct node {\nowned node[][] next := { { }, { { } } }; }", error("2:24", infinite));

    //the last one of the circle gives the error, and what only leads to the circle has none
    expect_errors("struct a { owned b[] x := { { } }; }\nstruct b { owned a[] y := { { } }; }\nstruct c { a z = { }; func g(a p = { }) { } }", error("2:27", infinite));
    expect_errors("struct a { owned b[] x := { { } }; }\nstruct b { owned c[] y := { { } }; }\nstruct c { owned a[] z := { { } }; i32 w = 1; }", error("3:27", infinite));
    //two separate circles
    expect_errors("struct a {\nowned a[] x := { { y := { } } };\nowned a[] y := { { x := { } } }; }", error("2:16", infinite) + error("3:16", infinite));

    for (const auto code : {
        "struct node { owned node[] next := { }; }",
        "struct node { i32 value = 0; owned node[] next := { { next := { } } }; }",
        "struct a { owned b[] x := { { }, { } }; owned b[] y := { { } }; } struct b { i32 z = 1; owned a[] w := { }; }",
        "struct a { owned b[] x := { { } }; } struct b { owned a[] y := { { x := { } } }; }"
    }) {
        expect_errors(code, "");
    }
}

TEST(lists_as_default_value, infinite_values_in_generic_code) {
    const std::string infinite = "This default value would be infinite, because the values in it need the same default value again";

    //the template already shows it, so it is not repeated for each instance
    expect_errors("struct node<T> {\nowned node<T>[] next := { { } }; } func f(node<i32> a, node<i64> b) { }", error("2:25", infinite + "."));

    //only this argument completes the circle
    const std::string cell = "struct cell<T> { owned T[] items := { { } }; } struct point { i32 x = 1; }\n";
    expect_errors(cell + "func f(cell<point> a) { }", "");
    expect_errors(cell + "struct node { owned cell<node>[] cells := { { } }; }", "2:15 `cell<node>` cannot be used: " + infinite + " (1:37).\n");
    expect_errors(cell + "struct node { owned cell<node>[] cells := { { items := { } } }; }", "");
}
