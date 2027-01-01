//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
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
        {"i32[5];", "(new owned i32[] 5)"},
        {"i32[0];", "(new owned i32[] 0)"},
        {"i32[n];", "(new owned i32[] n)"},
        {"i32[n + 1];", "(new owned i32[] (+ n 1))"},
        {"string[n];", "(new owned string[] n)"},
        {"point[n];", "(new owned point[] n)"},
        {"m::point[n];", "(new owned m::point[] n)"},
        {"box<i32>[n];", "(new owned box<i32>[] n)"},
        {"box<i32[2]>[n];", "(new owned box<i32[2]>[] n)"},
        //a size after the first one is a part of the type if it is known
        {"i32[n][m];", "(new owned i32[][] n m)"},
        {"i32[n][4];", "(new owned i32[][4] n 4)"},
        {"i32[3][4];", "(new owned i32[][4] 3 4)"},
        {"i32[n][2 * 2];", "(new owned i32[][4] n (* 2 2))"},
        {"i32[n][4][m];", "(new owned i32[][4][] n 4 m)"},
        //nothing is created after an empty `[]`
        {"i32[n][];", "(new owned i32[][] n)"},
        {"i32[n][][];", "(new owned i32[][][] n)"},
        {"i32[n][][4];", "(new owned i32[][][4] n)"},
        {"i32[n][m][];", "(new owned i32[][][] n m)"},
        {"i32[n][4][];", "(new owned i32[][4][] n 4)"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(declarations, body), expected);
    }
}

TEST(new_arrays, in_statements) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"owned i32[] a := i32[n];", "(define a (:= a (new owned i32[] n)))"},
        {"owned i32[] a <- i32[n];", "(define a (<- a (new owned i32[] n)))"},
        {"owned const i32[] a := i32[n];", "(define a (:= a (new owned i32[] n)))"},
        {"owned i32[][4] a := i32[n][4];", "(define a (:= a (new owned i32[][4] n 4)))"},
        {"var a := i32[n][4]; a[0][3];", "(define a (:= a (new owned i32[][4] n 4))) (at (at a 0) 3)"},
        {"i32[] a; a = i32[5];", "(define a) (= a (new owned i32[] 5))"},
        {"owned i32[][] a := i32[n][]; a[0] := { 1 }; a[1] := i32[10];", "(define a (:= a (new owned i32[][] n))) (:= (at a 0) owned i32[]{1}) (:= (at a 1) (new owned i32[] 10))"},
        {"owned i32[][] a := { i32[n], { 1 } };", "(define a (:= a owned i32[][]{(new owned i32[] n) owned i32[]{1}}))"},
        //brackets directly after the type belong to the new array
        {"(i32[n])[4];", "(at (new owned i32[] n) 4)"},
        {"i32[(i32[n])[0]];", "(new owned i32[] (at (new owned i32[] n) 0))"},
        //a variable is nearer than a type with the same name
        {"i32[] point; point[n];", "(define point) (at point n)"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(declarations, body), expected);
    }

    parsed_source source("owned i32[] a := i32[5]; module m { struct s { } owned s[] b := s[2]; }");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_module(source.get_module("")), "(define a (:= a (new owned i32[] 5)))");
    EXPECT_EQ(describe_module(source.get_module("m")), "(define b (:= b (new owned m::s[] 2)))");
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
    EXPECT_EQ(describe("", "const i32 c = 4; i32[c];"), "(define c (= c 4)) (new owned i32[] c)");
    EXPECT_EQ(describe("", "const i32 c = 4; i32[n][c];"), "(define c (= c 4)) (new owned i32[][4] n c)");
    EXPECT_EQ(describe("", "const i32 c = 4; i32[n][c * 2 + 1];"), "(define c (= c 4)) (new owned i32[][9] n (+ (* c 2) 1))");
    EXPECT_EQ(describe("", "const i32 c = 4; i32[n][][c];"), "(define c (= c 4)) (new owned i32[][][4] n)");
    EXPECT_EQ(describe("const i32 c = 4;", "i32[n][c];"), "(new owned i32[][4] n c)");
    EXPECT_EQ(describe("", "i32[n][i32(1.5)];"), error("3:8", unknown_constant));

    //a `const` variable of which the value is only known at runtime creates new dynamic arrays
    EXPECT_EQ(describe("", "const i32 k = n; i32[n][k];"), "(define k (= k n)) (new owned i32[][] n k)");

    //see /docs/language/types/arrays.md#arrays: a conversion of an integer constant is a constant as well
    EXPECT_EQ(describe("", "i32[n][i32(4)];"), "(new owned i32[][4] n i32(4))");

    //these values are only known at runtime
    EXPECT_EQ(describe("", "const i32 c = 4; i32[n][c + m];"), "(define c (= c 4)) (new owned i32[][] n (+ c m))");
    EXPECT_EQ(describe("", "i32[n][c];", "(i32 n, const i32 c)"), "(new owned i32[][] n c)");
    EXPECT_EQ(describe("", "i32[n][i32(m)];"), "(new owned i32[][] n i32(m))");
}

//see /docs/language/types/arrays.md#arrays
TEST(new_arrays, elements_with_modifiers) {
    const std::string parameters = "(i32 n, point p, ref point q, owned ref point o)";
    const std::string types = "struct point { i32 x; }";

    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"owned ref point[] a := owned ref point[n];", "(define a (:= a (new owned ref point[] n)))"},
        {"owned (ref point)[] a := ref point[n];", "(define a (:= a (new owned (ref point)[] n)))"},
        {"owned (ptr point)[] a := ptr point[n];", "(define a (:= a (new owned (ptr point)[] n)))"},
        {"owned ref point[][] a := owned ref point[n][];", "(define a (:= a (new owned ref point[][] n)))"},
        {"owned (ref func())[] a := ref func()[n];", "(define a (:= a (new owned (ref func())[] n)))"},
        {"owned (ref point)[] a := { p, q };", "(define a (:= a owned (ref point)[]{p q}))"},
        {"owned ref point[] a := { new point { x = 1 }, null };", "(define a (:= a owned ref point[]{(new point{(= x 1)}) null}))"},
        {"owned ref point[] a := { <- o };", "(define a (:= a owned ref point[]{(<- o)}))"},
        {"ref point[2] a = { p, q };", "(define a (= a ref point[2]{p q}))"},
        {"owned ref point[] a; a[0] := new point { x = 1 };", "(define a) (:= (at a 0) (new point{(= x 1)}))"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(types, body, parameters), expected);
    }

    EXPECT_EQ(describe(types, "owned ref point[] a := { o };", parameters), error("3:26", "The type `owned ref point` needs `:=` for `null` and `new`, and `<-` for every other value."));
    EXPECT_EQ(describe(types, "ref point;", parameters), error("3:1", unknown_token));
}

//see /docs/language/types/arrays.md#ownership
TEST(new_arrays, owner) {
    const std::string parameters = "(i32 n, bool c, i32[] b, owned i32[] o)";
    const auto no_owner = [](const std::string_view position, const std::string &type) { return error(position, "A new array needs an owner, and `" + type + "` does not own its array. Use a type with `owned`."); };
    const std::string needs_move = "The type `owned i32[]` needs `:=` for `null`, a list and a new array, and `<-` for every other value.";

    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"i32[] a := i32[n];", no_owner("3:9", "i32[]")},
        {"const i32[] a := { 1 };", no_owner("3:15", "const i32[]")},
        {"b := i32[n];", no_owner("3:3", "i32[]")},
        {"b <- { 1 };", no_owner("3:3", "i32[]")},
        {"b := c ? b : i32[n];", no_owner("3:3", "i32[]")},
        {"owned i32[] a := o;", error("3:15", needs_move)},
        {"o := b;", error("3:3", needs_move)},
        {"owned i32[] a = i32[n];", error("3:15", needs_move)},
        {"owned i32[] a <- o;", "(define a (<- a o))"},
        {"i32[] a := o;", "(define a (:= a o))"},
        {"b = i32[n];", "(= b (new owned i32[] n))"},
        {"o := null;", "(:= o null)"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe("", body, parameters), expected);
    }
}

//see /docs/language/variables.md#zero-value
TEST(new_arrays, zero_values) {
    EXPECT_EQ(describe(declarations, "counter[n];"), "(new owned counter[] n)");
    EXPECT_EQ(describe(declarations, "file[n];"), error("3:1", no_zero_value));
    EXPECT_EQ(describe(declarations, "file[0];"), error("3:1", no_zero_value));
    EXPECT_EQ(describe(declarations, "file[n][4];"), error("3:1", no_zero_value));
    EXPECT_EQ(describe(declarations, "pair[n][m];"), error("3:1", no_zero_value));
    //the elements are null, so no file is created
    EXPECT_EQ(describe(declarations, "file[n][];"), "(new owned file[][] n)");
    EXPECT_EQ(describe(declarations, "file[n][][4];"), "(new owned file[][][4] n)");

    EXPECT_EQ(describe("struct a { private constructor() { } }", "a[n];"), error("3:1", "This constructor of `a` is private, so it can only be used inside that struct."));
    expect_errors("struct a { private constructor() { } func g() { a[5]; } }", "");
}

TEST(new_arrays, generic_code) {
    const std::string code = "struct file { constructor(i32 h) { } } struct list<T> { owned T[] items; constructor(i32 n) { items := T[n]; } func rows(i32 n) { T[n][2]; T[n][]; } }\nfunc make<T>(T x, i32 n) -> owned T[] { return T[n]; }\n";
    parsed_source source((code + "func f(list<i32[]> a) { a.rows(1); list<string>(5); make(1, 2); }").c_str());
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("list<string>::constructor")), "(:= items (new owned string[] n))");
    EXPECT_EQ(describe_function(source.get_function("list<i32[]>::rows")), "(new owned (i32[2][])[] n 2) (new owned (owned (i32[])[])[] n)");
    EXPECT_EQ(describe_function(source.get_function("make<i64>")), "(return (new owned i64[] n))");

    expect_errors(code + "func f() { list<file>(5); }", "3:12 `list<file>::constructor` cannot be used: " + std::string(no_zero_value).substr(0, no_zero_value.size() - 1) + " (1:104).\n");

    parsed_source references("struct point { } func g<T>() { T[5]; } func f() { g<ref point>(); g<owned ref point>(); }");
    ASSERT_EQ(references.describe_errors(), "");
    EXPECT_EQ(describe_function(references.get_function("g<ref point>")), "(new owned (ref point)[] 5)");
    EXPECT_EQ(describe_function(references.get_function("g<owned ref point>")), "(new owned ref point[] 5)");
}

TEST(new_arrays, overloads) {
    const std::string code = "func g(i32[] a) { } func g(i32[][4] a) -> i32 { return 1; } func g(string a) { }";
    EXPECT_EQ(describe(code, "g(i32[n]);"), "g[(new owned i32[] n)]");
    EXPECT_EQ(describe(code, "i32 a = g(i32[n][4]);"), "(define a (= a g[(new owned i32[][4] n 4)]))");
    EXPECT_EQ(describe(code, "g(i32[n][m]);"), error("3:1", "None of the functions with this name accepts these arguments."));
}

//see /docs/language/functions.md#default-values
TEST(new_arrays, default_values) {
    parsed_source source(R"(
        struct shape { owned u8[] a := u8[4 * 1024]; owned point[] b := point[2]; owned m::point[][3] c := m::point[2][3]; owned i32[][] d := { i32[2], { 1 } }; owned box<point>[] e := box<point>[1]; owned file[][] g := file[2][]; list<i32> h = { }; }
        struct point { i32 x; i32 y = 5; }
        struct file { constructor(i32 h) { } }
        struct box<T> { T value; }
        struct list<T> { owned T[] items := T[8]; }
        module m { struct point { } }
        func f(i32[] a := i32[10], const i32[] b := i32[0]) { }
    )");
    ASSERT_EQ(source.describe_errors(), "");

    for (const auto &[name, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"a", "(new owned u8[] (* 4 1024))"},
        {"b", "(new owned point[] 2)"},
        {"c", "(new owned m::point[][3] 2 3)"},
        {"d", "owned i32[][]{(new owned i32[] 2) owned i32[]{1}}"},
        {"e", "(new owned box<point>[] 1)"},
        {"g", "(new owned file[][] 2)"}
    }) {
        SCOPED_TRACE(name);
        EXPECT_EQ(describe_default_value(source, "shape", name), expected);
    }

    EXPECT_EQ(describe_default_value(source, "list<i32>", "items"), "(new owned i32[] 8)");
    EXPECT_EQ(describe_signature(source.get_function("f")), "(i32[] a = (new owned i32[] 10), const i32[] b = (new owned i32[] 0))");
}

TEST(new_arrays, invalid_default_values) {
    constexpr std::string_view not_constant = "Expected a constant expression. Only literals, constants, `sizeof`, enum values, integer conversions and calculations with them can be used.";

    for (const auto &[declaration, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"owned i32[] b := i32[n]", error("2:22", not_constant)},
        {"owned i32[] b := i32[2][n]", error("2:25", not_constant)},
        {"owned i32[][] b := { i32[n] }", error("2:26", not_constant)},
        {"owned i32[] b := i32[g()]", error("2:22", not_constant)},
        {"owned i32[] b := i32[-1]", error("2:22", negative_size)},
        {"owned counter[] b := counter[2]", error("2:22", needs_constructor)},
        {"owned counter[][] b := { counter[2] }", error("2:26", needs_constructor)},
        {"owned file[] b := file[2]", error("2:19", no_zero_value)}
    }) {
        SCOPED_TRACE(declaration);
        const std::string types = std::string(declarations) + " func g() -> i32 { return 1; }";
        EXPECT_EQ(parsed_source(shade::cstring(("struct s { i32[] a;\n" + std::string(declaration) + "; } " + types).c_str())).describe_errors(), expected);
        EXPECT_EQ(parsed_source(shade::cstring(("func h(i32[] a,\n" + std::string(declaration) + ") { } " + types).c_str())).describe_errors(), expected);
    }

    //another parameter is not a constant, and another field is not visible
    for (const auto &[declaration, position] : std::vector<std::pair<std::string_view, std::string_view>>{{"i32 b = a[0]", "2:9"}, {"owned i32[] b := { a[0] }", "2:20"}}) {
        SCOPED_TRACE(declaration);
        expect_errors("func h(i32[] a,\n" + std::string(declaration) + ") { }", error(position, not_constant));
        expect_errors("struct s { i32[] a;\n" + std::string(declaration) + "; }", error(position, unknown_token));
    }

    expect_errors("struct counter { constructor() { } } struct list<T> { owned T[] items := T[8]; }\nfunc f(list<counter> a) { }", "2:8 `list<counter>` cannot be used: " + std::string(needs_constructor).substr(0, needs_constructor.size() - 1) + " (1:74).\n");
}

//see /docs/language/structs.md#fields
TEST(new_arrays, infinite_default_values) {
    const std::string infinite = "This default value would be infinite, because the values in it need the same default value again.";

    expect_errors("struct node {\nowned node[] next := node[1]; }", error("2:22", infinite));
    expect_errors("struct node {\nowned node[][2] next := node[1][2]; }", error("2:25", infinite));
    expect_errors("struct node {\nowned node[][] next := { node[1] }; }", error("2:24", infinite));
    expect_errors("struct a { owned b[] x := b[1]; }\nstruct b { owned a[] y := { { } }; }", error("2:27", infinite));
    //a field without a default value contains the one that needs itself
    expect_errors("struct a { b x; }\nstruct b { owned a[] y := a[1]; }", error("2:27", infinite));
    expect_errors("struct a { b[2] x; }\nstruct b { owned a[] y := a[1]; }", error("2:27", infinite));

    for (const auto code : {
        "struct node { owned node[] next := node[0]; }",
        "struct node { owned node[][2] next := node[0][2]; }",
        "struct node { owned node[][] next := node[1][]; }",
        "struct node { owned i32[] next := i32[1]; }",
        "struct a { b[] x; } struct b { owned a[] y := a[1]; }",
        "struct a { ref b x; } struct b { owned a[] y := a[1]; }"
    }) {
        expect_errors(code, "");
    }
}

//see /docs/language/types/arrays.md#errors
TEST(new_arrays, size_must_be_an_integer) {
    constexpr std::string_view code = "enum color { red } struct point { i32 x; } func nothing() { }";
    constexpr std::string_view signature = "(i32 n, f64 x, f32 y, bool b, char c, color e, string s, point p, u8 u, u64 w, ref i32 r, ptr i64 q, ref f64 rx, i32[] a)";
    constexpr std::string_view no_integer = "Expected an integer.";

    for (const std::string_view size : {"x", "y", "b", "c", "e", "s", "p", "rx", "a", "x + 1", "n * 1.5", "!b", "n < 5", "s[0]", "char(n)", "f64(n)", "true", "char(5)"}) {
        SCOPED_TRACE(size);
        const std::string text(size);
        const std::string start = "3:";

        for (const auto &[before, after] : std::vector<std::pair<std::string, std::string>>{{"i32[", "];"}, {"i32[n][", "];"}, {"i32[", "][n];"}, {"i32[", "][4];"}, {"i32[n][][", "];"}}) {
            SCOPED_TRACE(before);
            const parsed_source source(shade::cstring((std::string(code) + "\nfunc f" + std::string(signature) + " {\n" + before + text + after + " }").c_str()));
            EXPECT_EQ(get_only_error_message(source), no_integer);
            EXPECT_EQ(source.context.get_errors().front().position.line, 3);
            EXPECT_GE(source.context.get_errors().front().position.column, before.length() + 1);
        }
    }

    for (const std::string_view size : {"n", "u", "w", "r", "q", "n + 1", "i32(x)", "i32(c)", "i32(e)", "a[0]", "lengthof(a)", "b ? n : 1", "'a'", "b ? 'a' : 'b'", "1 << n"}) {
        SCOPED_TRACE(size);
        const parsed_source source(shade::cstring((std::string(code) + "\nfunc f" + std::string(signature) + " { i32[" + std::string(size) + "]; i32[" + std::string(size) + "][4]; }").c_str()));
        EXPECT_EQ(source.describe_errors(), "");
    }

    EXPECT_EQ(describe(code, "i32[nothing()];"), error("3:5", "This function does not return a value, so its result cannot be used."));
    EXPECT_EQ(describe(code, "i32[n][i32('b')];"), "(new owned i32[][98] n i32(98))");
}

TEST(new_arrays, type_of_a_size_in_generic_code) {
    constexpr std::string_view code = "func make<T>(T n) -> owned i32[] {\nreturn i32[n]; }\n";
    expect_errors(std::string(code) + "func f(i32 a, u8 b) { make(a); make(b); }", "");

    for (const std::string_view type : {"f64", "bool", "char"}) {
        SCOPED_TRACE(type);
        const parsed_source source(shade::cstring((std::string(code) + "func f(" + std::string(type) + " a) { make(a); }").c_str()));
        EXPECT_TRUE(get_only_error_message(source).ends_with("`make<" + std::string(type) + ">` cannot be used: Expected an integer (2:12).")) << source.describe_errors();
    }

    //this does not depend on the argument
    expect_errors("func make<T>(f64 n) { T[n]; }", error("1:25", "Expected an integer."));
}
