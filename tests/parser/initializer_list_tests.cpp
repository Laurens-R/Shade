//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/ast/ast_node.hpp>
#include <compiler/compile_context.hpp>
#include <compiler/meta/function_definition.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

namespace {
    constexpr std::string_view without_type = "The struct of this list is not known here. Write its name before the `{`.";
    constexpr std::string_view invalid_field = "Expected the name of a field, followed by `=`, `:=` or `<-` and a value.";
    constexpr std::string_view array_list = "A list with the elements of an array is not supported yet.";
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
        {"line { from = { z = 1 }, to = { x = 1, x = 2 } };", error("3:17", "The struct `point` has no field `z`.") + error("3:40", "The field `x` is in this list more than once.")},
        {"i32[] a = { 1, 2, 3 };", error("3:11", array_list)},
        {"i32[] a = { };", error("3:11", array_list)}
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
