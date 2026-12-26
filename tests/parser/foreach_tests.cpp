//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#include <cstddef>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/lexer/language_token.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/module_definition.hpp>
#include <compiler/frontend/parser/parser.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

namespace {
    constexpr std::string_view unknown_token = "Could not parse expression. Unknown token found.";
    constexpr std::string_view missing_in = "Expected `in` between the variable and the array of a `foreach`.";
    constexpr std::string_view missing_declaration = "Expected a type and a name before the `in`.";
    constexpr std::string_view unexpected_token = "Only `in` can follow the name of the variable in a `foreach`.";
    constexpr std::string_view no_array = "A `foreach` can only go through the elements of an array or the characters of a string.";
    constexpr std::string_view owned_variable = "The variable of a `foreach` cannot be an `owned ref`, because the array still owns its elements.";
    constexpr std::string_view declarations = "struct point { i32 x; i32 y = 5; } struct file { constructor(i32 h) { } } struct box<T> { T value; } func make() -> i32[] { return { 1 }; }";
    constexpr std::string_view parameters = "(i32[] items, i32[3] fixed, point[] points, i32[][4] grid, i32 n)";

    /// The statements of `f`, or all errors. The body is on line 3.
    std::string describe(const std::string_view body, const std::string_view signature = parameters, const std::string_view code = declarations) {
        parsed_source source(shade::cstring((std::string(code) + "\nfunc f" + std::string(signature) + " {\n" + std::string(body) + " }").c_str()));
        return source.context.get_errors().empty() ? describe_function(source.get_function("f")) : source.describe_errors();
    }

    /// The type of the variable with the name `x` in `f`, or all errors.
    std::string describe_variable_type(const std::string_view body, const std::string_view signature = parameters) {
        parsed_source source(shade::cstring((std::string(declarations) + "\nfunc f" + std::string(signature) + " {\n" + std::string(body) + " }").c_str()));

        if (!source.context.get_errors().empty()) {
            return source.describe_errors();
        }

        for (const auto &variable : source.get_function("f")->variables) {
            if (variable.name == "x") {
                return describe_type(variable.type_declaration);
            }
        }

        return "<no variable>";
    }

    std::string error(const std::string_view position, const std::string_view message) {
        return std::string(position) + " " + std::string(message) + "\n";
    }
}

//see /docs/language/statements.md#foreach
TEST(foreach_loops, nodes) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"foreach (i32 x in items) { }", "(foreach (define x) items {})"},
        {"foreach (i32 x in items) { x = 0; n = x; }", "(foreach (define x) items {(= x 0) (= n x)})"},
        {"foreach (ref i32 x in fixed) { x = 0; }", "(foreach (define x) fixed {(= x 0)})"},
        {"foreach (point p in points) { p.x; }", "(foreach (define p) points {p.x})"},
        {"foreach (i32 x in make()) { }", "(foreach (define x) make[] {})"},
        {"foreach (i32 x in i32[n]) { }", "(foreach (define x) (new owned i32[] n) {})"},
        {"foreach (i32 x in grid[0]) { }", "(foreach (define x) (at grid 0) {})"},
        {"foreach (i32[] row in grid) { foreach (i32 x in row) { n = x; } }", "(foreach (define row) grid {(foreach (define x) row {(= n x)})})"},
        {"if (n) { foreach (i32 x in items) { } }", "(if bool(n) {(foreach (define x) items {})})"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(body), expected);
    }

    parsed_source source("func f(i32[] items) { foreach (ref i32 x in items) { x = 0; } }");
    ASSERT_EQ(source.describe_errors(), "");
    const auto &loop = source.get_function("f")->ast->at(0);
    EXPECT_EQ(loop.type, shade::ast_node_types::loop_foreach);
    ASSERT_EQ(loop.get_argument_node_count(), 2);
    EXPECT_EQ(loop.get_argument_node(0).type, shade::ast_node_types::variable_definition);
    EXPECT_EQ(loop.get_argument_node(0).get_child_node_count(), 0);
    EXPECT_EQ(describe_type_of(loop.get_argument_node(0)), "ref i32");
    EXPECT_EQ(describe_type_of(loop.get_argument_node(1)), "i32[]");
    EXPECT_EQ(loop.get_child_node_count(), 1);
}

TEST(foreach_loops, variable_types) {
    for (const auto &[variable, array, expected] : std::vector<std::tuple<std::string, std::string, std::string_view>>{
        {"i32 x", "items", "i32"},
        {"i64 x", "items", "i64"},
        {"const i32 x", "items", "const i32"},
        {"ref i32 x", "items", "ref i32"},
        {"const ref i32 x", "items", "const ref i32"},
        {"ptr i32 x", "items", "ptr i32"},
        {"var x", "items", "ref i32"},
        {"var x", "fixed", "ref i32"},
        {"var x", "points", "ref point"},
        //nothing can refer to a whole fixed array, except a dynamic one
        {"var x", "grid", "i32[]"},
        {"var x", "make()", "ref i32"},
        {"var x", "i32[5][2]", "i32[]"}
    }) {
        SCOPED_TRACE(variable + " in " + array);
        EXPECT_EQ(describe_variable_type("foreach (" + variable + " in " + array + ") { }"), expected);
    }

    //the modifiers belong to the elements
    for (const auto &[array_type, expected] : std::vector<std::pair<std::string, std::string_view>>{
        {"ref i32[]", "ref i32"}, {"owned i32[]", "ref i32"}, {"const i32[]", "const ref i32"}, {"const ref i32[2]", "const ref i32"}, {"owned ref point[]", "ref point"}, {"owned i32[][]", "i32[]"}
    }) {
        SCOPED_TRACE(array_type);
        EXPECT_EQ(describe_variable_type("foreach (var x in a) { }", "(" + array_type + " a)"), expected);
    }

    EXPECT_EQ(describe_variable_type("foreach (ptr i32 x in a) { }", "(ptr i32[] a)"), "ptr i32");
    EXPECT_EQ(describe("foreach (var x in a) { }", "(ptr i32[] a)"), error("3:19", "Invalid combination of type modifiers."));

    //the elements exist already, so their type needs no zero value
    EXPECT_EQ(describe_variable_type("foreach (file x in a) { }", "(file[] a)"), "file");
}

TEST(foreach_loops, lists) {
    EXPECT_EQ(describe("foreach (i32 x in { 1, 2, 3 }) { }"), "(foreach (define x) owned i32[]{1 2 3} {})");
    EXPECT_EQ(describe("foreach (i32 x in { }) { }"), "(foreach (define x) owned i32[]{} {})");
    EXPECT_EQ(describe("foreach (const ref point p in { { x = 1 }, points[0] }) { }"), "(foreach (define p) owned point[]{point{(= x 1)} (at points 0)} {})");
    EXPECT_EQ(describe("foreach (i32[2] row in { { 1, 2 } }) { }"), "(foreach (define row) owned i32[][2]{i32[2]{1 2}} {})");

    EXPECT_EQ(describe("foreach (var x in { 1, 2 }) { x = 1; }"), error("3:19", "The type of this array is not known here. Store it in a variable with a type first."));
    EXPECT_EQ(describe("foreach (var x in { }) { }"), error("3:19", "The struct of this list is not known here. Write its name before the `{`."));
    EXPECT_EQ(describe("foreach (i32 x in { x = 1 }) { }"), error("3:19", "Only a struct can be created with an initializer list, and `i32[]` is not one."));
    EXPECT_EQ(describe("foreach (ref func() g in { f }) { }", "()"), "(foreach (define g) owned (ref func())[]{f} {})");
}

//see /docs/language/variables.md#scope
TEST(foreach_loops, variable_scope) {
    EXPECT_EQ(describe("foreach (i32 x in items) { } foreach (string x in { \"a\" }) { } i32 x = 1;"), "(foreach (define x) items {}) (foreach (define x) owned string[]{\"a\"} {}) (define x (= x 1))");
    EXPECT_EQ(describe("foreach (i32 x in items) { } x = 1;"), error("3:30", "Variable not found. Make sure to declare it at a valid scope."));
    EXPECT_EQ(describe("foreach (i32 n in items) { }"), error("3:14", "A variable or parameter with this name already exists in this scope."));
    EXPECT_EQ(describe("foreach (i32 x in items) { i32 x = 1; }"), error("3:32", "A variable or parameter with this name already exists in this scope."));

    //the variable only exists in the body, so the array is the one of the module
    EXPECT_EQ(describe("foreach (i32 x in x) { x = 1; }", "()", "owned i32[] x := { 1 };"), "(foreach (define x) x {(= x 1)})");
    EXPECT_EQ(describe("foreach (i32 x in x) { }", "()"), error("3:19", unknown_token));

    parsed_source source("owned i32[] items := { 1 }; foreach (var x in items) { i32 y = x; } module m { foreach (i32 x in items) { } i32 x = 2; }");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_module(source.get_module("")), "(define items (:= items owned i32[]{1})) (foreach (define x) items {(define y (= y x))})");
    EXPECT_EQ(describe_variables(source.get_module("")), "owned i32[] items;");
    EXPECT_EQ(describe_variables(source.get_module("m")), "i32 x;");
}

TEST(foreach_loops, errors) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"foreach () { }", error("3:9", missing_in)},
        {"foreach (i32 x) { }", error("3:9", missing_in)},
        {"foreach (i32 x : items) { }", error("3:9", missing_in)},
        {"foreach (in items) { }", error("3:10", missing_declaration)},
        {"foreach (x in items) { }", error("3:10", missing_declaration)},
        {"foreach (i32 in items) { }", error("3:10", missing_declaration)},
        {"foreach (missing x in items) { }", error("3:10", missing_declaration)},
        {"foreach (i32 x in) { }", error("3:18", "Expected an expression.")},
        {"foreach (i32 x = 5 in items) { }", error("3:16", unexpected_token)},
        {"foreach (i32 x y in items) { }", error("3:16", unexpected_token)},
        {"foreach (i32 5 in items) { }", error("3:14", "Invalid name. Expected an identifier.")},
        {"foreach (i32 x in items in items) { }", error("3:25", unknown_token)},
        {"foreach (i32 x in n) { }", error("3:19", no_array)},
        {"foreach (i32 x in points[0]) { }", error("3:19", no_array)},
        {"foreach (i32 x in null) { }", error("3:19", no_array)},
        {"foreach (owned ref point x in points) { }", error("3:26", owned_variable)},
        //everything after a wrong part is still checked, without repeating the same error
        {"foreach (i32 x in missing) { x = 1; unknown; }", error("3:19", unknown_token) + error("3:37", unknown_token)},
        {"foreach (var x in missing) { x = 1; x.y; n = x; }", error("3:19", unknown_token)},
        {"foreach (i32 x = 5 in items) { x = 1; }", error("3:16", unexpected_token)}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(body), expected);
    }
}

//see /docs/language/statements.md#characters-of-a-string
TEST(foreach_loops, characters_of_a_string) {
    constexpr std::string_view no_reference = "The variable of a `foreach` over a string gets a copy of each character, so it cannot be a `ref` or `ptr`.";
    const std::string_view signature = "(string s, const string t)";

    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"foreach (char c in \"h€\") { }", "(foreach (define c) \"h€\" {})"},
        {"foreach (var c in s) { c = 'a'; }", "(foreach (define c) s {(= c 97)})"},
        {"foreach (const char c in t) { }", "(foreach (define c) t {})"},
        {"foreach (string c in s + t) { }", "(foreach (define c) (+ s t) {})"},
        {"foreach (char c in s) { s = \"\"; }", "(foreach (define c) s {(= s \"\")})"},
        {"foreach (ref char c in s) { }", error("3:19", no_reference)},
        {"foreach (const ref char c in s) { }", error("3:25", no_reference)},
        {"foreach (ptr char c in s) { }", error("3:19", no_reference)},
        {"foreach (const ptr char c in s) { }", error("3:25", no_reference)}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(body, signature), expected);
    }

    EXPECT_EQ(describe_variable_type("foreach (var x in s) { }", signature), "char");
    EXPECT_EQ(describe_variable_type("foreach (var x in t) { x = 'a'; }", signature), "char");
}

//the elements of a constant array are constant, but a copy of one is not
TEST(foreach_loops, constant_arrays) {
    for (const std::string array_type : {"const i32[]", "const i32[2]", "const ref i32[]"}) {
        SCOPED_TRACE(array_type);
        const auto signature = "(" + array_type + " a)";
        EXPECT_EQ(describe_variable_type("foreach (i32 x in a) { x = 1; }", signature), "i32");
        EXPECT_EQ(describe_variable_type("foreach (const ref i32 x in a) { }", signature), "const ref i32");
        EXPECT_EQ(describe_variable_type("foreach (var x in a) { x = 1; }", signature), error("3:26", "This is `const`, or a part of something that is, so it cannot be changed."));
    }
}

TEST(foreach_loops, generic_code) {
    const std::string code = R"(
        func each<T>(T items) { foreach (var x in items) { x; } }
        func copy<T>(T[] items) { foreach (T x in items) { T y = x; } foreach (T z in { items[0] }) { } }
        func number<T>(T items) { foreach (i32 x in items) { } }
    )";
    parsed_source source(shade::cstring((code + "func f(i32[] a, string[2] b) { each(a); each(b); copy(a); number(a); }").c_str()));
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_type(source.get_function("each<i32[]>")->variables.at(0).type_declaration), "ref i32");
    EXPECT_EQ(describe_type(source.get_function("each<string[2]>")->variables.at(0).type_declaration), "ref string");
    EXPECT_EQ(describe_function(source.get_function("copy<i32>")), "(foreach (define x) items {(define y (= y x))}) (foreach (define z) owned i32[]{(at items 0)} {})");

    expect_errors("func each<T>(T items) { foreach (var x in items) { } }\nfunc f() { each(5); }", "2:12 `each<i64>` cannot be used: A `foreach` can only go through the elements of an array or the characters of a string (1:43).\n");
}

TEST(foreach_loops, damaged_source_does_not_crash) {
    const parsed_source undamaged("func f(i32[] a) { foreach (var x in a) { if (x) { break; } continue; } foreach (i32[] y in i32[3][2]) { y[0]; } } owned i32[][] b := i32[1][]; foreach (i32 c in { 1, 2 }) { }");
    ASSERT_EQ(undamaged.describe_errors(), "");
    const auto &tokens = undamaged.tokens;

    const auto parse = [](const std::vector<shade::language_token> &damaged_tokens) {
        shade::compile_context context;
        auto parser = shade::parser(context, damaged_tokens);
        parser.first_mapping_pass();
        parser.second_parsing_pass();
    };

    for (size_t index = 0; index < tokens.size(); ++index) {
        SCOPED_TRACE("token " + std::to_string(index) + ": " + tokens[index].text.to_c_string());

        auto without_token = tokens;
        without_token.erase(without_token.begin() + static_cast<std::ptrdiff_t>(index));
        EXPECT_NO_THROW(parse(without_token));

        for (const auto &replacement : tokens) {
            auto replaced = tokens;
            replaced[index] = replacement;
            EXPECT_NO_THROW(parse(replaced)) << replacement.text.to_c_string();
        }
    }
}
