//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

namespace {
    constexpr std::string_view no_struct_value = "`new` must be followed by a constructor call, an initializer list or the zero value of a struct.";
    constexpr std::string_view without_owner = "An object that is created with `new` needs an owner, so it can only go to an `owned ref`, with `:=` or `<-`.";
    constexpr std::string_view declarations = "struct node { i32 value; constructor(i32 v) { value = v; } constructor(string s, i32 v = 1) { } } struct point { i32 x; i32 y = 5; } struct pair { owned ref node first; owned ref point second; }";

    /// The statements of `f`, or all errors. The body is on line 3.
    std::string describe(const std::string_view code, const std::string_view body, const std::string_view signature = "()") {
        parsed_source source(shade::cstring((std::string(code) + "\nfunc f" + std::string(signature) + " {\n" + std::string(body) + " }").c_str()));
        return source.context.get_errors().empty() ? describe_function(source.get_function("f")) : source.describe_errors();
    }

    std::string error(const std::string_view position, const std::string_view message) {
        return std::string(position) + " " + std::string(message) + "\n";
    }
}

//see /docs/language/structs.md#objects-with-their-own-memory
TEST(allocations, struct_values) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"owned ref node a := new node(5);", "(define a (:= a (new node[5])))"},
        {"owned ref node a <- new node(5);", "(define a (<- a (new node[5])))"},
        {"owned ref node a := new node(\"a\", 2);", "(define a (:= a (new node[\"a\" 2])))"},
        {"owned ref node a := new node(1 + 2);", "(define a (:= a (new node[(+ 1 2)])))"},
        {"owned ref node a; a := new node(a.value);", "(define a) (:= a (new node[a.value]))"},
        {"owned ref point p := new point { x = 1, y = 2 };", "(define p (:= p (new point{(= x 1) (= y 2)})))"},
        {"owned ref point p := new { x = 1 };", "(define p (:= p (new point{(= x 1)})))"},
        {"owned ref point p; p := new { x = 1 };", "(define p) (:= p (new point{(= x 1)}))"},
        {"owned ref point p := new point();", "(define p (:= p (new point())))"},
        //after `new`, the name can only be that of a type
        {"owned ref node node := new node(5);", "(define node (:= node (new node[5])))"},
        {"pair p = { first := new node(5), second := new { x = 1 } };", "(define p (= p pair{(:= first (new node[5])) (:= second (new point{(= x 1)}))}))"},
        {"var a := new node(5);", "(define a (:= a (new node[5])))"},
        {"var a <- new node(5);", "(define a (<- a (new node[5])))"},
        {"owned ref pair p := new pair { first := new node(5), second := null };", "(define p (:= p (new pair{(:= first (new node[5])) (:= second null)})))"},
        //a chain works on the new object
        {"new node(5).value;", "(new node[5]).value"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(declarations, body), expected);
    }

    EXPECT_EQ(describe("module m { struct a { } }", "owned ref m::a a := new m::a();"), "(define a (:= a (new m::a())))");
    EXPECT_EQ(describe(declarations, "return new node(5);", "() -> owned ref node"), "(return (new node[5]))");
    EXPECT_EQ(describe(declarations, "return new { x = 1 };", "() -> owned ref point"), "(return (new point{(= x 1)}))");
}

TEST(allocations, types) {
    parsed_source source(shade::cstring((std::string(declarations) + " func f() { var a := new node(5); var b <- new point { x = 1 }; owned ref point c := new { x = 1 }; }").c_str()));
    ASSERT_EQ(source.describe_errors(), "");

    const auto *function = source.get_function("f");
    EXPECT_EQ(describe_type(function->variables.at(0).type_declaration), "owned ref node");
    EXPECT_EQ(describe_type(function->variables.at(1).type_declaration), "owned ref point");

    const auto &allocation = function->ast->at(0).get_child_node(0).get_child_node(1);
    ASSERT_EQ(allocation.type, shade::ast_node_types::alloc);
    EXPECT_EQ(describe_type_of(allocation), "owned ref node");

    const auto &call = allocation.get_child_node(0);
    ASSERT_EQ(call.type, shade::ast_node_types::function_call);
    EXPECT_EQ(describe_type_of(call), "node");
    EXPECT_EQ(describe_signature(call.related_function_definition), "(i32 v)");

    const auto &allocated_list = function->ast->at(2).get_child_node(0).get_child_node(1);
    EXPECT_EQ(describe_type_of(allocated_list), "owned ref point");
    EXPECT_EQ(describe_type_of(allocated_list.get_child_node(0)), "point");
}

TEST(allocations, constructors) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"owned ref node a := new node();", error("3:25", "The type `node` has no constructor that can be called without values, so a value is required here.")},
        {"owned ref node a := new node(null, 1, 2);", error("3:25", "None of the functions with this name accepts these arguments.")},
        {"owned ref point p := new point(1);", error("3:26", "The type `point` has no constructor, so it cannot be created from values between parentheses.")},
        {"owned ref node a := new node { value = 1 };", error("3:25", "The type `node` has a constructor, so it cannot be created with an initializer list.")},
        {"owned ref node a := new { value = 1 };", error("3:25", "The type `node` has a constructor, so it cannot be created with an initializer list.")},
        {"owned ref point p := new point { z = 1 };", error("3:34", "The struct `point` has no field `z`.")}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(declarations, body), expected);
    }

    EXPECT_EQ(describe("struct a { private constructor(i32 x) { } func copy() -> owned ref a { return new a(1); } }", "owned ref a b := new a(1);"),
              error("3:22", "This constructor of `a` is private, so it can only be used inside that struct."));
    EXPECT_EQ(describe("struct a { constructor(i32 x = 1) { } }", "owned ref a b := new a();"), "(define b (:= b (new a[])))");
}

TEST(allocations, without_struct_value) {
    for (const auto &[body, position] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"owned ref node a := new;", "3:21"},
        {"owned ref node a := new node;", "3:21"},
        {"owned ref node a := new 5;", "3:21"},
        {"owned ref node a := new (node(5));", "3:21"},
        {"owned ref i32 a := new i32(5);", "3:20"},
        {"owned ref i32 a := new i32();", "3:20"},
        {"owned ref i32[] a := new i32[5];", "3:22"},
        {"owned ref string a := new string(5);", "3:23"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(declarations, body), error(position, no_struct_value));
    }

    EXPECT_EQ(describe(declarations, "owned ref node a := new missing(5);"), error("3:25", "Could not parse expression. Unknown token found."));
    EXPECT_EQ(describe(declarations, "var a := new { x = 1 };"), error("3:10", "The struct of this list is not known here. Write its name before the `{`."));
}

TEST(allocations, without_owner) {
    for (const auto &[body, position] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"ref node a := new node(5);", "3:12"},
        {"const ref node a := new node(5);", "3:18"},
        {"ptr node a := new node(5);", "3:12"},
        {"ref node a <- new node(5);", "3:12"},
        {"node a = new node(5);", "3:8"},
        {"var a = new node(5);", "3:7"},
        {"owned ref node a; a = new node(5);", "3:21"},
        {"ref point a := new { x = 1 };", "3:13"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(declarations, body), error(position, without_owner));
    }

    EXPECT_EQ(describe(declarations, "owned ref node a = new node(5);"), error("3:18", "The type `owned ref node` needs `:=` for `null` and `new`, and `<-` for every other value."));
}

TEST(allocations, arguments) {
    const std::string code = std::string(declarations) + " func store(owned ref node n) { } func keep(owned ref point p) { } func use(ref node n) { } func use(owned ref node n) { } func use(node n) { } func put(owned ref point p) { } func put(point p) { }";

    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"store(new node(5));", "store[(new node[5])]"},
        {"store(<- new node(5));", "store[(<- (new node[5]))]"},
        {"keep(new { x = 1 });", "keep[(new point{(= x 1)})]"},
        {"keep(<- new { x = 1 });", "keep[(<- (new point{(= x 1)}))]"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(code, body), expected);
    }

    //only an `owned ref` can be the owner
    for (const auto &[call, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"use(new node(5));", "(owned ref node n)"}, {"put(new point { x = 1 });", "(owned ref point p)"}, {"put(new { x = 1 });", "(owned ref point p)"}, {"put({ x = 1 });", "(point p)"}
    }) {
        SCOPED_TRACE(call);
        parsed_source source(shade::cstring((code + " func f() { " + call.data() + " }").c_str()));
        ASSERT_EQ(source.describe_errors(), "");
        EXPECT_EQ(describe_signature(source.get_function("f")->ast->at(0).related_function_definition), expected);
    }
}

TEST(allocations, overload_that_becomes_the_owner) {
    const std::string code = std::string(declarations) + " func make() -> owned ref node { return new node(5); } func use(ref node n) { } func use(owned ref node n) { } func look(ref node n) { } func look(i32 x) { } func show(ref point p) { } func show(i32 x) { }";

    //a `ref` parameter only borrows a new object, so it is the last choice
    for (const auto &[call, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"use(new node(5));", "(owned ref node n)"}, {"use(make());", "(owned ref node n)"}, {"look(new node(5));", "(ref node n)"}, {"look(make());", "(ref node n)"}, {"show(new { x = 1 });", "(ref point p)"}
    }) {
        SCOPED_TRACE(call);
        parsed_source source(shade::cstring((code + " func f() { " + call.data() + " }").c_str()));
        ASSERT_EQ(source.describe_errors(), "");
        EXPECT_EQ(describe_signature(source.get_function("f")->ast->at(0).related_function_definition), expected);
    }
}

TEST(allocations, generic_structs) {
    const std::string code = "struct box<T> { T value; constructor(T v) { value <- v; } } struct cell<T> { T value; }";

    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"owned ref box<i64> a := new box(5);", "(define a (:= a (new box<i64>[5])))"},
        {"owned ref box<i32> a := new box<i32>(5);", "(define a (:= a (new box<i32>[5])))"},
        {"owned ref cell<i64> a := new cell { value = 5 };", "(define a (:= a (new cell<i64>{(= value 5)})))"},
        {"owned ref cell<i32> a := new { value = 5 };", "(define a (:= a (new cell<i32>{(= value 5)})))"},
        {"owned ref cell<i32> a := new cell<i32>();", "(define a (:= a (new cell<i32>())))"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(code, body), expected);
    }
}

//see /docs/language/generics/using-parameters.md#what-a-generic-parameter-supports
TEST(allocations, in_generic_code) {
    const std::string code = std::string(declarations) + "\nfunc make<T>() { owned ref T a := new T(5); }\nfunc empty<T>() { owned ref T a := new T(); var b := new T(); }\nfunc wrap<T>(T x) { ref T a := new T(5); }\n";

    parsed_source source(shade::cstring((code + "func f() { make<node>(); empty<point>(); }").c_str()));
    EXPECT_EQ(source.describe_errors(), error("4:29", without_owner));
    EXPECT_EQ(describe_function(source.get_function("make<node>")), "(define a (:= a (new node[5])))");
    EXPECT_EQ(describe_function(source.get_function("empty<point>")), "(define a (:= a (new point()))) (define b (:= b (new point())))");
    EXPECT_EQ(describe_type(source.get_function("empty<point>")->variables.at(1).type_declaration), "owned ref point");

    expect_errors("func make<T>() { owned ref T a := new T(5); }\nfunc f() { make<i32>(); }", "2:12 `make<i32>` cannot be used: `new` must be followed by a constructor call, an initializer list or the zero value of a struct (1:35).\n");
}
