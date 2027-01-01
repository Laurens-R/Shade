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
    constexpr std::string_view no_length = "`lengthof` can only be used for an array or a string.";
    constexpr std::string_view unknown_token = "Could not parse expression. Unknown token found.";
    constexpr std::string_view value_count = "`lengthof` needs exactly one value between the parentheses.";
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
        {"lengthof(items);", "(lengthof items)"},
        {"lengthof(fixed);", "(lengthof fixed)"},
        {"lengthof(grid[n]);", "(lengthof (at grid n))"},
        {"lengthof(text);", "(lengthof text)"},
        {"lengthof(\"abc\");", "(lengthof \"abc\")"},
        {"lengthof(text + \"a\");", "(lengthof (+ text \"a\"))"},
        {"lengthof(reference);", "(lengthof reference)"},
        {"lengthof(p.items);", "(lengthof p.items)"},
        {"lengthof(make());", "(lengthof make[])"},
        {"lengthof(i32[n]);", "(lengthof (new owned i32[] n))"},
        {"lengthof((items));", "(lengthof items)"},
        {"lengthof(string(n));", "(lengthof string(n))"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(body), expected);
    }

    parsed_source source("func f(i32[3] items) { lengthof(items); }");
    ASSERT_EQ(source.describe_errors(), "");
    const auto &length = source.get_function("f")->ast->at(0);
    EXPECT_EQ(length.type, shade::ast_node_types::length_of_statement);
    EXPECT_EQ(describe_type_of(length), "u64");
    ASSERT_EQ(length.get_child_node_count(), 1);
    EXPECT_EQ(describe_type_of(length.get_child_node(0)), "i32[3]");
}

TEST(length, in_expressions) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"u64 a = lengthof(items) - 1;", "(define a (= a (- (lengthof items) 1)))"},
        {"var a = lengthof(items);", "(define a (= a (lengthof items)))"},
        {"items[lengthof(items) - 1];", "(at items (- (lengthof items) 1))"},
        {"i32[lengthof(items)];", "(new owned i32[] (lengthof items))"},
        {"for (u64 i = 0; i < lengthof(items); i += 1) { items[i]; }", "(for (define i (= i 0)) (< i (lengthof items)) (+= i 1) {(at items i)})"},
        {"if (lengthof(text) == lengthof(items)) { }", "(if (== (lengthof text) (lengthof items)) {})"},
        //only literals and `const` variables are known during compilation
        {"owned i32[][] a := i32[n][lengthof(fixed)];", "(define a (:= a (new owned i32[][] n (lengthof fixed))))"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(body), expected);
    }

    //an i32 and a u64 have no common type
    EXPECT_EQ(describe("n < lengthof(items);"), error("3:3", "`i32` and `u64` cannot be converted to the same type."));
}

TEST(length, errors) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"lengthof(n);", error("3:10", no_length)},
        {"lengthof(5);", error("3:10", no_length)},
        {"lengthof('a');", error("3:10", no_length)},
        {"lengthof(p);", error("3:10", no_length)},
        {"lengthof(null);", error("3:10", no_length)},
        {"lengthof(make);", error("3:10", no_length)},
        {"lengthof(ptr(8));", error("3:10", no_length)},
        {"lengthof(nothing());", error("3:10", no_length)},
        {"lengthof(lengthof(items));", error("3:10", no_length)},
        {"lengthof();", error("3:1", value_count)},
        {"lengthof(items, text);", error("3:1", value_count)},
        {"lengthof({ 1, 2 });", error("3:10", "The type of this array is not known here. Store it in a variable with a type first.")},
        {"lengthof(missing);", error("3:10", unknown_token)},
        {"lengthof;", error("3:1", unknown_token)},
        {"lengthof[0];", error("3:1", unknown_token)},
        {"lengthof(items).x;", error("3:16", "This value has no members. Only structs have them.")},
        {"lengthof(items)[0];", error("3:16", "Only an array, a string and a `ptr` can have an index.")}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(body), expected);
    }

    EXPECT_NE(describe("lengthof(<- items);"), "(lengthof (move items))");
    EXPECT_NE(describe("lengthof(items) = 5;"), "(= (lengthof items) 5)");
}

//see /docs/language/lexical-structure.md#keywords
TEST(length, is_not_a_keyword_without_of) {
    EXPECT_EQ(describe("i32 length = 1; length + n;"), "(define length (= length 1)) (+ length n)");
    EXPECT_EQ(describe("length(items);"), error("3:1", unknown_token));

    parsed_source source("struct line { f32 length; } func length(line l) -> f32 { return l.length; } func f(line l) { length(l); }");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(source.get_function("f")->ast->at(0).type, shade::ast_node_types::function_call);
}

//see /docs/language/generics/using-parameters.md#when-errors-are-found
TEST(length, generic_code) {
    const std::string code = "struct list<T> { T[] items; func count() -> u64 { return lengthof(items); } }\nfunc size<T>(T value) -> u64 { return lengthof(value); }\n";
    parsed_source source(shade::cstring((code + "func f(list<i32> a, string[2] b) { a.count(); size(b); size(\"a\"); }").c_str()));
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("list<i32>::count")), "(return (lengthof items))");
    EXPECT_EQ(describe_function(source.get_function("size<string[2]>")), "(return (lengthof value))");

    expect_errors(code + "func f() { size(5); }", "3:12 `size<i64>` cannot be used: `lengthof` can only be used for an array or a string (2:48).\n");
    //the type of the result does not depend on the generic parameter
    expect_errors("func f<T>(T value) { lengthof(value).x; }", "1:37 This value has no members. Only structs have them.\n");
}
