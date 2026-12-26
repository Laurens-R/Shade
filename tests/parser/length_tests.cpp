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
    constexpr std::string_view no_length = "`length` can only be used for an array or a string.";
    constexpr std::string_view unknown_token = "Could not parse expression. Unknown token found.";
    constexpr std::string_view value_count = "`length` needs exactly one value between the parentheses.";
    constexpr std::string_view declarations = "struct point { i32 x; i32[] items; } func make() -> i32[] { return { 1 }; } func nothing() { }";
    constexpr std::string_view parameters = "(i32[] items, i32[3] fixed, i32[][4] grid, string text, point p, i32 n, ref i32[] reference, ptr i32 pointer)";

    /// The statements of `f`, or all errors. The body is on line 3.
    std::string describe(const std::string_view body) {
        parsed_source source(shade::cstring((std::string(declarations) + "\nfunc f" + std::string(parameters) + " {\n" + std::string(body) + " }").c_str()));
        return source.context.get_errors().empty() ? describe_function(source.get_function("f")) : source.describe_errors();
    }

    std::string error(const std::string_view position, const std::string_view message) {
        return std::string(position) + " " + std::string(message) + "\n";
    }
}

//see /docs/language/types/arrays.md#arrays and /docs/language/types/primitive-types.md#strings
TEST(length, values) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"length(items);", "(length items)"},
        {"length(fixed);", "(length fixed)"},
        {"length(grid[n]);", "(length (at grid n))"},
        {"length(text);", "(length text)"},
        {"length(\"abc\");", "(length \"abc\")"},
        {"length(text + \"a\");", "(length (+ text \"a\"))"},
        {"length(reference);", "(length reference)"},
        {"length(p.items);", "(length p.items)"},
        {"length(make());", "(length make[])"},
        {"length(i32[n]);", "(length (new owned i32[] n))"},
        {"length((items));", "(length items)"},
        {"length(string(n));", "(length string(n))"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(body), expected);
    }

    parsed_source source("func f(i32[3] items) { length(items); }");
    ASSERT_EQ(source.describe_errors(), "");
    const auto &length = source.get_function("f")->ast->at(0);
    EXPECT_EQ(length.type, shade::ast_node_types::length_of_statement);
    EXPECT_EQ(describe_type_of(length), "u64");
    ASSERT_EQ(length.get_child_node_count(), 1);
    EXPECT_EQ(describe_type_of(length.get_child_node(0)), "i32[3]");
}

TEST(length, in_expressions) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"u64 a = length(items) - 1;", "(define a (= a (- (length items) 1)))"},
        {"var a = length(items);", "(define a (= a (length items)))"},
        {"items[length(items) - 1];", "(at items (- (length items) 1))"},
        {"i32[length(items)];", "(new owned i32[] (length items))"},
        {"for (u64 i = 0; i < length(items); i += 1) { items[i]; }", "(for (define i (= i 0)) (< i (length items)) (+= i 1) {(at items i)})"},
        {"if (length(text) == length(items)) { }", "(if (== (length text) (length items)) {})"},
        //only literals and `const` variables are known during compilation
        {"owned i32[][] a := i32[n][length(fixed)];", "(define a (:= a (new owned i32[][] n (length fixed))))"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(body), expected);
    }

    //an i32 and a u64 have no common type
    EXPECT_EQ(describe("n < length(items);"), error("3:3", "`i32` and `u64` cannot be converted to the same type."));
}

TEST(length, errors) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"length(n);", error("3:8", no_length)},
        {"length(5);", error("3:8", no_length)},
        {"length('a');", error("3:8", no_length)},
        {"length(p);", error("3:8", no_length)},
        {"length(null);", error("3:8", no_length)},
        {"length(make);", error("3:8", no_length)},
        {"length(ptr(8));", error("3:8", no_length)},
        {"length(nothing());", error("3:8", no_length)},
        {"length(length(items));", error("3:8", no_length)},
        {"length();", error("3:1", value_count)},
        {"length(items, text);", error("3:1", value_count)},
        {"length({ 1, 2 });", error("3:8", "The type of this array is not known here. Store it in a variable with a type first.")},
        {"length(missing);", error("3:8", unknown_token)},
        {"length;", error("3:1", unknown_token)},
        {"length[0];", error("3:1", unknown_token)},
        {"length(items).x;", error("3:14", "This value has no members. Only structs have them.")},
        {"length(items)[0];", error("3:14", "Only an array, a string and a `ptr` can have an index.")}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(body), expected);
    }

    EXPECT_NE(describe("length(<- items);"), "(length (move items))");
    EXPECT_NE(describe("length(items) = 5;"), "(= (length items) 5)");
}

//see /docs/language/generics/using-parameters.md#when-errors-are-found
TEST(length, generic_code) {
    const std::string code = "struct list<T> { T[] items; func count() -> u64 { return length(items); } }\nfunc size<T>(T value) -> u64 { return length(value); }\n";
    parsed_source source(shade::cstring((code + "func f(list<i32> a, string[2] b) { a.count(); size(b); size(\"a\"); }").c_str()));
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("list<i32>::count")), "(return (length items))");
    EXPECT_EQ(describe_function(source.get_function("size<string[2]>")), "(return (length value))");

    expect_errors(code + "func f() { size(5); }", "3:12 `size<i64>` cannot be used: `length` can only be used for an array or a string (2:46).\n");
    //the type of the result does not depend on the generic parameter
    expect_errors("func f<T>(T value) { length(value).x; }", "1:35 This value has no members. Only structs have them.\n");
}
