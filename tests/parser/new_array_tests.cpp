//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/ast/ast_node.hpp>
#include <compiler/compile_context.hpp>
#include <compiler/meta/function_definition.hpp>
#include <compiler/meta/program_structure.hpp>
#include <compiler/meta/type_definition.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

namespace {
    constexpr std::string_view unknown_token = "Could not parse expression. Unknown token found.";
    constexpr std::string_view missing_size = "A new array needs a size between its first brackets.";
    constexpr std::string_view negative_size = "The size of an array cannot be negative.";
    constexpr std::string_view invalid_element_size = "The size of an array must be at least 1.";
    constexpr std::string_view unused_size = "This size would not be used, because the arrays before it are null. Only `[]` or a size that is known during compilation can follow a `[]`.";
    constexpr std::string_view unknown_constant = "A conversion of a floating-point value or a `? :` cannot be used after the first size yet. Write the number itself, or use a constant.";
    constexpr std::string_view needs_constructor = "The elements of this array need a constructor, so it is not a constant expression.";
    constexpr std::string_view no_zero_value = "The type `file` has no constructor that can be called without values, so a value is required here.";
    constexpr std::string_view declarations = "struct point { i32 x; i32 y = 5; } struct file { constructor(i32 h) { } } struct counter { constructor() { } } struct pair { file f; } struct box<T> { T value; } module m { struct point { } }";

    /// The statements of `f`, or all errors. The body is on line 3.
    std::string describe(const std::string_view code, const std::string_view body, const std::string_view signature = "(i32 n, i32 m)") {
        parsed_source source(shade::cstring((std::string(code) + "\nfunc f" + std::string(signature) + " {\n" + std::string(body) + " }").c_str()));
        return source.context.get_errors().empty() ? describe_function(source.get_function("f")) : source.describe_errors();
    }

    std::string error(const std::string_view position, const std::string_view message) {
        return std::string(position) + " " + std::string(message) + "\n";
    }

    std::string describe_default_value(parsed_source &source, const std::string_view type_name, const std::string_view field_name) {
        auto *const type = source.context.get_program_structure().get_type_definition(type_name);
        const auto *const field = type == nullptr ? nullptr : type->find_field(field_name);

        return field == nullptr || field->variable_expression == nullptr ? "<no default value>" : describe_node(*field->variable_expression);
    }
}

//see /docs/language/types/arrays.md#arrays
TEST(new_arrays, types_and_sizes) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"i32[5];", "(new i32[] 5)"},
        {"i32[0];", "(new i32[] 0)"},
        {"i32[n];", "(new i32[] n)"},
        {"i32[n + 1];", "(new i32[] (+ n 1))"},
        {"string[n];", "(new string[] n)"},
        {"point[n];", "(new point[] n)"},
        {"m::point[n];", "(new m::point[] n)"},
        {"box<i32>[n];", "(new box<i32>[] n)"},
        {"box<i32[2]>[n];", "(new box<i32[2]>[] n)"},
        //a size after the first one is a part of the type if it is known
        {"i32[n][m];", "(new i32[][] n m)"},
        {"i32[n][4];", "(new i32[][4] n 4)"},
        {"i32[3][4];", "(new i32[][4] 3 4)"},
        {"i32[n][2 * 2];", "(new i32[][4] n (* 2 2))"},
        {"i32[n][4][m];", "(new i32[][4][] n 4 m)"},
        //nothing is created after an empty `[]`
        {"i32[n][];", "(new i32[][] n)"},
        {"i32[n][][];", "(new i32[][][] n)"},
        {"i32[n][][4];", "(new i32[][][4] n)"},
        {"i32[n][m][];", "(new i32[][][] n m)"},
        {"i32[n][4][];", "(new i32[][4][] n 4)"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(declarations, body), expected);
    }
}

TEST(new_arrays, in_statements) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"i32[] a = i32[n];", "(define a (= a (new i32[] n)))"},
        {"i32[] a <- i32[n];", "(define a (<- a (new i32[] n)))"},
        {"const ref i32[] a := i32[n];", "(define a (:= a (new i32[] n)))"},
        {"i32[][4] a = i32[n][4];", "(define a (= a (new i32[][4] n 4)))"},
        {"var a = i32[n][4]; a[0][3];", "(define a (= a (new i32[][4] n 4))) (at (at a 0) 3)"},
        {"i32[] a; a = i32[5];", "(define a) (= a (new i32[] 5))"},
        {"i32[][] a = i32[n][]; a[0] = { 1 }; a[1] = i32[10];", "(define a (= a (new i32[][] n))) (= (at a 0) i32[]{1}) (= (at a 1) (new i32[] 10))"},
        {"i32[][] a = { i32[n], { 1 } };", "(define a (= a i32[][]{(new i32[] n) i32[]{1}}))"},
        //brackets directly after the type belong to the new array
        {"(i32[n])[4];", "(at (new i32[] n) 4)"},
        {"i32[(i32[n])[0]];", "(new i32[] (at (new i32[] n) 0))"},
        //a variable is nearer than a type with the same name
        {"i32[] point; point[n];", "(define point) (at point n)"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(declarations, body), expected);
    }

    parsed_source source("i32[] a = i32[5]; module m { struct s { } s[] b = s[2]; }");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_module(source.get_module("")), "(define a (= a (new i32[] 5)))");
    EXPECT_EQ(describe_module(source.get_module("m")), "(define b (= b (new m::s[] 2)))");
}

TEST(new_arrays, invalid_sizes) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"i32[];", error("3:4", missing_size)},
        {"i32[][n];", error("3:4", missing_size)},
        {"i32[ ];", error("3:6", "Expected an expression.")},
        {"i32[n][ ];", error("3:9", "Expected an expression.")},
        {"i32[-1];", error("3:5", negative_size)},
        {"i32[n][-1];", error("3:8", invalid_element_size)},
        {"i32[n][0];", error("3:8", invalid_element_size)},
        {"i32[n][][0];", error("3:10", invalid_element_size)},
        {"i32[n][][m];", error("3:10", unused_size)},
        {"i32[n][][m][4];", error("3:10", unused_size)},
        {"i32[2.5];", error("3:5", "Expected an integer.")},
        {"i32[n][\"a\"];", error("3:9", "Expected an integer.")},
        {"i32[null];", error("3:5", "Expected an integer.")},
        {"i32[{ 1 }];", error("3:5", "The type of this array is not known here. Store it in a variable with a type first.")},
        {"i32[a];", error("3:5", unknown_token)},
        {"missing[n];", error("3:1", unknown_token)},
        {"box[n];", error("3:1", "The generic arguments of this type are missing.")},
        {"i32[n].x;", error("3:7", "An array has no members.")},
        {"i32[n](5);", error("3:7", "This value is not a function, so it cannot be called.")},
        {"i32[n][0x7FFFFFFFFFFFFFFF];", error("3:4", "This array is too large.")}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(declarations, body), expected);
    }
}

//see /docs/language/variables.md#constants
TEST(new_arrays, constant_variables) {
    EXPECT_EQ(describe("", "const i32 c = 4; i32[c];"), "(define c (= c 4)) (new i32[] c)");
    EXPECT_EQ(describe("", "const i32 c = 4; i32[n][c];"), "(define c (= c 4)) (new i32[][4] n c)");
    EXPECT_EQ(describe("", "const i32 c = 4; i32[n][c * 2 + 1];"), "(define c (= c 4)) (new i32[][9] n (+ (* c 2) 1))");
    EXPECT_EQ(describe("", "const i32 c = 4; i32[n][][c];"), "(define c (= c 4)) (new i32[][][4] n)");
    EXPECT_EQ(describe("const i32 c = 4;", "i32[n][c];"), "(new i32[][4] n c)");
    EXPECT_EQ(describe("", "i32[n][i32(1.5)];"), error("3:8", unknown_constant));

    //a `const` variable of which the value is only known at runtime creates new dynamic arrays
    EXPECT_EQ(describe("", "const i32 k = n; i32[n][k];"), "(define k (= k n)) (new i32[][] n k)");

    //see /docs/language/types/arrays.md#arrays: a conversion of an integer constant is a constant as well
    EXPECT_EQ(describe("", "i32[n][i32(4)];"), "(new i32[][4] n i32(4))");

    //these values are only known at runtime
    EXPECT_EQ(describe("", "const i32 c = 4; i32[n][c + m];"), "(define c (= c 4)) (new i32[][] n (+ c m))");
    EXPECT_EQ(describe("", "i32[n][c];", "(i32 n, const i32 c)"), "(new i32[][] n c)");
    EXPECT_EQ(describe("", "i32[n][i32(m)];"), "(new i32[][] n i32(m))");
}

//see /docs/language/variables.md#zero-value
TEST(new_arrays, zero_values) {
    EXPECT_EQ(describe(declarations, "counter[n];"), "(new counter[] n)");
    EXPECT_EQ(describe(declarations, "file[n];"), error("3:1", no_zero_value));
    EXPECT_EQ(describe(declarations, "file[0];"), error("3:1", no_zero_value));
    EXPECT_EQ(describe(declarations, "file[n][4];"), error("3:1", no_zero_value));
    EXPECT_EQ(describe(declarations, "pair[n][m];"), error("3:1", no_zero_value));
    //the elements are null, so no file is created
    EXPECT_EQ(describe(declarations, "file[n][];"), "(new file[][] n)");
    EXPECT_EQ(describe(declarations, "file[n][][4];"), "(new file[][][4] n)");

    EXPECT_EQ(describe("struct a { private constructor() { } }", "a[n];"), error("3:1", "This constructor of `a` is private, so it can only be used inside that struct."));
    expect_errors("struct a { private constructor() { } func g() { a[5]; } }", "");
}

TEST(new_arrays, generic_code) {
    const std::string code = "struct file { constructor(i32 h) { } } struct list<T> { T[] items; constructor(i32 n) { items = T[n]; } func rows(i32 n) { T[n][2]; T[n][]; } }\nfunc make<T>(T x, i32 n) -> T[] { return T[n]; }\n";
    parsed_source source((code + "func f(list<i32[]> a) { a.rows(1); list<string>(5); make(1, 2); }").c_str());
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("list<string>::constructor")), "(= items (new string[] n))");
    EXPECT_EQ(describe_function(source.get_function("list<i32[]>::rows")), "(new i32[][2][] n 2) (new i32[][][] n)");
    EXPECT_EQ(describe_function(source.get_function("make<i64>")), "(return (new i64[] n))");

    expect_errors(code + "func f() { list<file>(5); }", "3:12 `list<file>::constructor` cannot be used: " + std::string(no_zero_value).substr(0, no_zero_value.size() - 1) + " (1:97).\n");
    expect_errors("struct point { } func g<T>() { T[5]; }\nfunc f() { g<ref point>(); }", "2:12 `g<ref point>` cannot be used: An array of references is not supported yet (1:32).\n");
}

TEST(new_arrays, overloads) {
    const std::string code = "func g(i32[] a) { } func g(i32[][4] a) -> i32 { return 1; } func g(string a) { }";
    EXPECT_EQ(describe(code, "g(i32[n]);"), "g[(new i32[] n)]");
    EXPECT_EQ(describe(code, "i32 a = g(i32[n][4]);"), "(define a (= a g[(new i32[][4] n 4)]))");
    EXPECT_EQ(describe(code, "g(i32[n][m]);"), error("3:1", "None of the functions with this name accepts these arguments."));
}

//see /docs/language/functions.md#default-values
TEST(new_arrays, default_values) {
    parsed_source source(R"(
        struct shape { u8[] a = u8[4 * 1024]; point[] b = point[2]; m::point[][3] c = m::point[2][3]; i32[][] d = { i32[2], { 1 } }; box<point>[] e = box<point>[1]; file[][] g = file[2][]; list<i32> h = { }; }
        struct point { i32 x; i32 y = 5; }
        struct file { constructor(i32 h) { } }
        struct box<T> { T value; }
        struct list<T> { T[] items = T[8]; }
        module m { struct point { } }
        func f(i32[] a = i32[10], const ref i32[] b := i32[0]) { }
    )");
    ASSERT_EQ(source.describe_errors(), "");

    for (const auto &[name, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"a", "(new u8[] (* 4 1024))"},
        {"b", "(new point[] 2)"},
        {"c", "(new m::point[][3] 2 3)"},
        {"d", "i32[][]{(new i32[] 2) i32[]{1}}"},
        {"e", "(new box<point>[] 1)"},
        {"g", "(new file[][] 2)"}
    }) {
        SCOPED_TRACE(name);
        EXPECT_EQ(describe_default_value(source, "shape", name), expected);
    }

    EXPECT_EQ(describe_default_value(source, "list<i32>", "items"), "(new i32[] 8)");
    EXPECT_EQ(describe_signature(source.get_function("f")), "(i32[] a = (new i32[] 10), const ref i32[] b = (new i32[] 0))");
}

TEST(new_arrays, invalid_default_values) {
    constexpr std::string_view not_constant = "Expected a constant expression. Only literals, constants, `sizeof`, enum values, integer conversions and calculations with them can be used.";

    for (const auto &[declaration, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"i32[] b = i32[n]", error("2:15", not_constant)},
        {"i32[] b = i32[2][n]", error("2:18", not_constant)},
        {"i32[][] b = { i32[n] }", error("2:19", not_constant)},
        {"i32[] b = i32[g()]", error("2:15", not_constant)},
        {"i32[] b = i32[-1]", error("2:15", negative_size)},
        {"counter[] b = counter[2]", error("2:15", needs_constructor)},
        {"counter[][] b = { counter[2] }", error("2:19", needs_constructor)},
        {"file[] b = file[2]", error("2:12", no_zero_value)}
    }) {
        SCOPED_TRACE(declaration);
        const std::string types = std::string(declarations) + " func g() -> i32 { return 1; }";
        EXPECT_EQ(parsed_source(shade::cstring(("struct s { i32[] a;\n" + std::string(declaration) + "; } " + types).c_str())).describe_errors(), expected);
        EXPECT_EQ(parsed_source(shade::cstring(("func h(i32[] a,\n" + std::string(declaration) + ") { } " + types).c_str())).describe_errors(), expected);
    }

    //another parameter is not a constant, and another field is not visible
    for (const auto &[declaration, position] : std::vector<std::pair<std::string_view, std::string_view>>{{"i32 b = a[0]", "2:9"}, {"i32[] b = { a[0] }", "2:13"}}) {
        SCOPED_TRACE(declaration);
        expect_errors("func h(i32[] a,\n" + std::string(declaration) + ") { }", error(position, not_constant));
        expect_errors("struct s { i32[] a;\n" + std::string(declaration) + "; }", error(position, unknown_token));
    }

    expect_errors("struct counter { constructor() { } } struct list<T> { T[] items = T[8]; }\nfunc f(list<counter> a) { }", "2:8 `list<counter>` cannot be used: " + std::string(needs_constructor).substr(0, needs_constructor.size() - 1) + " (1:67).\n");
}

//see /docs/language/structs.md#fields
TEST(new_arrays, infinite_default_values) {
    const std::string infinite = "This default value would be infinite, because the values in it need the same default value again.";

    expect_errors("struct node {\nnode[] next = node[1]; }", error("2:15", infinite));
    expect_errors("struct node {\nnode[][2] next = node[1][2]; }", error("2:18", infinite));
    expect_errors("struct node {\nnode[][] next = { node[1] }; }", error("2:17", infinite));
    expect_errors("struct a { b[] x = b[1]; }\nstruct b { a[] y = { { } }; }", error("2:20", infinite));
    //a field without a default value contains the one that needs itself
    expect_errors("struct a { b x; }\nstruct b { a[] y = a[1]; }", error("2:20", infinite));
    expect_errors("struct a { b[2] x; }\nstruct b { a[] y = a[1]; }", error("2:20", infinite));

    for (const auto code : {
        "struct node { node[] next = node[0]; }",
        "struct node { node[][2] next = node[0][2]; }",
        "struct node { node[][] next = node[1][]; }",
        "struct node { i32[] next = i32[1]; }",
        "struct a { b[] x; } struct b { a[] y = a[1]; }",
        "struct a { ref b x; } struct b { a[] y = a[1]; }"
    }) {
        expect_errors(code, "");
    }
}
