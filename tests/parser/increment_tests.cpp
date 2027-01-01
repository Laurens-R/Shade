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
    constexpr std::string_view not_assignable = "`++` and `--` can only change a variable, field or element, or the result of a call that returns a `ref` or `ptr`.";
    constexpr std::string_view constant = "This is `const`, or a part of something that is, so it cannot be changed.";
    constexpr std::string_view released = "This value is released after the statement, so it cannot be assigned to. Only a call that returns a `ref`, `ptr` or dynamic array can be used here.";
    constexpr std::string_view declarations = "struct point { i32 x; const i32 y = 1; func get() -> ref i32 { return x; } } func next() -> i32 { return 1; } func find(i32 a) -> ref point { return null; }";
    constexpr std::string_view parameters = "(i32 i, i32 j, u8 small, f32 price, bool c, string s, const i32 k, ref i32 r, ptr u16 p, const ref i32 view, i32[] items, point v, const point w)";

    /// The statements of `f`, or all errors. The body is on line 3.
    std::string describe(const std::string_view body) {
        parsed_source source(shade::cstring((std::string(declarations) + "\nfunc f" + std::string(parameters) + " {\n" + std::string(body) + " }").c_str()));
        return source.context.get_errors().empty() ? describe_function(source.get_function("f")) : source.describe_errors();
    }

    /// The type of the first statement of `f`.
    std::string describe_type_of_statement(const std::string_view body) {
        parsed_source source(shade::cstring((std::string(declarations) + "\nfunc f" + std::string(parameters) + " {\n" + std::string(body) + " }").c_str()));
        EXPECT_EQ(source.describe_errors(), "");
        return describe_type_of(source.get_function("f")->ast->at(0));
    }

    std::string error(const std::string_view position, const std::string_view message) {
        return std::string(position) + " " + std::string(message) + "\n";
    }

    std::string invalid_operand(const std::string_view position, const std::string_view type) {
        return error(position, "This operator cannot be used with the type `" + std::string(type) + "`.");
    }
}

//see /docs/language/expressions.md#increment-and-decrement
TEST(increment, operands) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"i++;", "(i ++)"},
        {"i--;", "(i --)"},
        {"++i;", "(++ i)"},
        {"--i;", "(-- i)"},
        {"small++;", "(small ++)"},
        {"--price;", "(-- price)"},
        {"r++;", "(r ++)"},
        {"--p;", "(-- p)"},
        {"v.x++;", "(v.x ++)"},
        {"++v.x;", "(++ v.x)"},
        {"items[next()]++;", "((at items next[]) ++)"},
        {"++items[i++];", "(++ (at items (i ++)))"},
        {"v.get()++;", "(v.get[] ++)"},
        {"find(1).x--;", "(find[1].x --)"},
        {"(i)++;", "(i ++)"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(body), expected);
    }
}

TEST(increment, in_expressions) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"i32 x = i++ + i++;", "(define x (= x (+ (i ++) (i ++))))"},
        {"i32 x = i+++j;", "(define x (= x (+ (i ++) j)))"},
        {"i32 x = i + ++j;", "(define x (= x (+ i (++ j))))"},
        {"i32 x = i - --j;", "(define x (= x (- i (-- j))))"},
        {"i32 x = i-- - j;", "(define x (= x (- (i --) j)))"},
        {"-i++;", "(- (i ++))"},
        {"-++i;", "(- (++ i))"},
        {"!i++;", "(! bool((i ++)))"},
        {"++i * j--;", "(* (++ i) (j --))"},
        {"i++ * 2;", "(* (i ++) 2)"},
        {"small++ + i;", "(+ i32((small ++)) i)"},
        {"next() + i++;", "(+ next[] (i ++))"},
        {"i = i++;", "(= i (i ++))"},
        {"items[i++] += ++j;", "(+= (at items (i ++)) (++ j))"},
        {"c ? i++ : --j;", "(? c (i ++) (-- j))"},
        {"i++ < j ? 1 : 2;", "(? (< (i ++) j) 1 2)"},
        {"find(i++);", "find[(i ++)]"},
        {"for (i = 0; i < 10; ++i) { }", "(for (= i 0) (< i 10) (++ i) {})"},
        {"for (i32 x = 0; x < 10; x++) { }", "(for (define x (= x 0)) (< x 10) (x ++) {})"},
        {"while (i--) { }", "(while bool((i --)) {})"},
        {"return; i++;", "return (i ++)"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(body), expected);
    }
}

TEST(increment, types) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"i++;", "i32"}, {"++small;", "u8"}, {"price--;", "f32"}, {"r++;", "i32"}, {"++p;", "u16"}, {"v.get()++;", "i32"}, {"small++ * 2;", "u8"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe_type_of_statement(body), expected);
    }

    parsed_source source("func f(i32 a) { a++; --a; }");
    ASSERT_EQ(source.describe_errors(), "");
    const auto &nodes = *source.get_function("f")->ast;

    for (const size_t index : {0, 1}) {
        EXPECT_EQ(nodes[index].type, shade::ast_node_types::increment);
        EXPECT_EQ(nodes[index].get_child_node_count(), 1);
        EXPECT_EQ(describe_node(nodes[index].get_child_node(0)), "a");
    }

    EXPECT_TRUE(nodes[0].is_postfix);
    EXPECT_FALSE(nodes[1].is_postfix);
}

TEST(increment, errors) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"5++;", error("3:2", not_assignable)},
        {"--5;", error("3:1", not_assignable)},
        {"null++;", error("3:5", not_assignable)},
        {"\"a\"++;", error("3:4", not_assignable)},
        {"(i + j)++;", error("3:8", not_assignable)},
        {"i++ ++;", error("3:5", not_assignable)},
        {"++i++;", error("3:1", not_assignable)},
        {"++ ++i;", error("3:1", not_assignable)},
        {"++-i;", error("3:1", not_assignable)},
        {"i32(i)++;", error("3:7", not_assignable)},
        {"lengthof(items)++;", error("3:16", not_assignable)},
        {"(c ? i : j)++;", error("3:12", not_assignable)},
        {"(c ? v : w).x++;", error("3:14", not_assignable)},
        {"{ 1 }[0]++;", ""},
        {"ptr(8)++;", error("3:7", not_assignable)},
        {"next()++;", error("3:7", released)},
        {"++next();", error("3:1", released)},
        {"k++;", error("3:2", constant)},
        {"--view;", error("3:1", constant)},
        {"w.x++;", error("3:4", constant)},
        {"v.y++;", error("3:4", constant)},
        {"c++;", invalid_operand("3:2", "bool")},
        {"--s;", invalid_operand("3:1", "string")},
        {"v++;", invalid_operand("3:2", "point")},
        {"items++;", invalid_operand("3:6", "i32[]")},
        {"i ++ j;", error("3:6", "the result of `++` and `j` are two values with nothing joining them — an operator or a `,` separator is missing.")},
        {"++;", error("3:1", "`++` has no value to its right.")},
        {"i * ++;", error("3:5", "`++` has no value to its right.")},
        {"i++.x;", error("3:4", "This value has no members. Only structs have them.")},
        {"i++[0];", error("3:4", "Only an array, a string and a `ptr` can have an index.")},
        {"i++(1);", error("3:4", "This value is not a function, so it cannot be called.")},
        {"missing++;", error("3:1", "Could not parse expression. Unknown token found.")},
        {"i32 x++;", ""},
        {"i++ = 5;", ""}
    }) {
        SCOPED_TRACE(body);

        if (expected.empty()) {
            EXPECT_FALSE(describe(body).starts_with("(")) << describe(body);
        } else {
            EXPECT_EQ(describe(body), expected);
        }
    }

    expect_errors("struct point { i32 x; const i32 y; constructor() { x++; y = 1; } func f() { ++x; this.x--; } }", "");
    expect_errors("struct point { const i32 y; constructor() { y++; } }", error("1:46", constant));
    expect_errors("func g() { } func f() { g++; }", error("1:26", not_assignable));
    expect_errors("func f(ref func() g) { g++; }", error("1:25", "A function cannot be changed. Use `:=` to refer to another function."));
    expect_errors("i32 a = 1; a++; func f() { ::a--; }", "");
    expect_errors("i32[5++] a;", error("1:6", not_assignable));
    expect_errors("i32 a = a++;", error("1:9", "This variable has no value yet, because its declaration has not run at this point."));
}

//see /docs/language/generics/using-parameters.md#when-errors-are-found
TEST(increment, generic_code) {
    const std::string code = "func f<T>(T x) -> T {\nx++; return ++x; }\n";
    parsed_source source(shade::cstring((code + "func g(u8 a, f64 b) { f(a); f(b); }").c_str()));
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("f<u8>")), "(x ++) (return (++ x))");
    EXPECT_EQ(describe_type_of(source.get_function("f<u8>")->ast->at(0)), "u8");
    EXPECT_EQ(describe_type_of(source.get_function("f<f64>")->ast->at(0)), "f64");

    expect_errors(code + "func g(string a) { f(a); }", "3:20 `f<string>` cannot be used: This operator cannot be used with the type `string` (2:2).\n3:20 `f<string>` cannot be used: This operator cannot be used with the type `string` (2:13).\n");
    expect_errors("func f<T>(const T x) { x++; }", error("1:25", constant));
    expect_errors("func f<T>(T[] x) { x++; }", error("1:21", "This operator cannot be used with the type `T[]`."));
}
