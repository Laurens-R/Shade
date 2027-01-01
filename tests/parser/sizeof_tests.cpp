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
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

namespace {
    constexpr std::string_view unknown_token = "Could not parse expression. Unknown token found.";
    constexpr std::string_view value_count = "`sizeof` needs exactly one type or value between the parentheses.";
    constexpr std::string_view not_constant = "Expected a constant expression. Only literals, constants, `sizeof`, enum values, integer conversions and calculations with them can be used.";
    constexpr std::string_view declarations = "struct point { i32 x; i32 y; func get() -> ref i32 { return x; } } struct node { i32 value; } struct pair<A, B> { A a; B b; } struct none { } func make() -> point { return { x = 1, y = 1 }; } func nothing() { } module m { struct line { u8 a; } }";
    constexpr std::string_view parameters = "(point p, ref point r, i32 n, bool c, u8 small, string s, i32[] items, i32[3] fixed, owned ref node node, pair<u8, i64> both)";

    /// The statements of `f`, or all errors. The body is on line 3.
    std::string describe(const std::string_view body) {
        parsed_source source(shade::cstring((std::string(declarations) + "\nfunc f" + std::string(parameters) + " {\n" + std::string(body) + " }").c_str()));
        return source.context.get_errors().empty() ? describe_function(source.get_function("f")) : source.describe_errors();
    }

    /// The types of the fields of a struct with its size, such as `u8[4] i32: 8`.
    std::string describe_fields(parsed_source &source, const std::string_view path, const size_t generic_parameter_count = 0) {
        const auto *const type = source.context.get_program_structure().get_type_definition(path, generic_parameter_count);

        if (type == nullptr) {
            return "<no struct>";
        }

        std::string fields;

        for (const auto &field : type->fields) {
            fields += (fields.empty() ? "" : " ") + describe_type(field.type_declaration);
        }

        return fields + ": " + std::to_string(type->get_size());
    }

    std::string error(const std::string_view position, const std::string_view message) {
        return std::string(position) + " " + std::string(message) + "\n";
    }

    /// The type and size of the `sizeof` with this between the parentheses.
    std::string describe_size(const std::string_view value) {
        parsed_source source(shade::cstring((std::string(declarations) + "\nfunc f" + std::string(parameters) + " {\nsizeof(" + std::string(value) + "); }").c_str()));

        if (!source.context.get_errors().empty()) {
            return source.describe_errors();
        }

        const auto &node = source.get_function("f")->ast->at(0);
        EXPECT_EQ(node.type, shade::ast_node_types::sizeof_statement);
        EXPECT_EQ(describe_type_of(node), "u64");
        EXPECT_FALSE(node.has_child_nodes());

        return describe_type(*node.measured_type) + ": " + std::to_string(node.measured_type->get_size());
    }
}

//see /docs/language/expressions.md#size-of-a-type
TEST(size_of, types) {
    for (const auto &[value, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"i32", "i32: 4"},
        {"string", "string: 16"},
        {"point", "point: 8"},
        {"none", "none: 0"},
        {"m::line", "m::line: 1"},
        {"ref point", "ref point: 16"},
        {"owned ref point", "owned ref point: 16"},
        {"ptr point", "ptr point: 8"},
        {"const i32", "const i32: 4"},
        {"i32[3]", "i32[3]: 12"},
        {"i32[2 + 1][2]", "i32[3][2]: 24"},
        {"i32[]", "i32[]: 16"},
        {"point[]", "point[]: 16"},
        {"pair<u8, i32>", "pair<u8, i32>: 8"},
        {"pair<u8, i32>[]", "pair<u8, i32>[]: 16"},
        {"owned pair<u8, i32>[]", "owned pair<u8, i32>[]: 16"},
        {"ptr i32[3]", "ptr i32[3]: 24"},
        {"ref func()[2]", "ref func()[2]: 32"},
        {"owned ref point[3][]", "owned ref point[3][]: 48"},
        {"ref pair<u8, i32>[2]", "ref pair<u8, i32>[2]: 32"},
        {"ref func(i32, i32) -> i32", "ref func(i32, i32) -> i32: 16"},
        //a variable comes before a type, also in the fields of a struct
        {"node", "owned ref node: 16"},
        {"::node", "node: 4"},
        {"ref node", "ref node: 16"}
    }) {
        SCOPED_TRACE(value);
        EXPECT_EQ(describe_size(value), expected);
    }
}

TEST(size_of, values) {
    for (const auto &[value, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"p", "point: 8"},
        {"r", "ref point: 16"},
        {"(r)", "ref point: 16"},
        {"p.x", "i32: 4"},
        {"p.get()", "ref i32: 16"},
        {"items", "i32[]: 16"},
        {"items[0]", "i32: 4"},
        {"fixed", "i32[3]: 12"},
        {"fixed[0]", "i32: 4"},
        {"both", "pair<u8, i64>: 16"},
        {"s", "string: 16"},
        {"5", "i64: 8"},
        {"1.5", "f64: 8"},
        {"true", "bool: 1"},
        {"\"hello\"", "string: 16"},
        {"small + n", "i32: 4"},
        {"n == 1", "bool: 1"},
        {"n++", "i32: 4"},
        {"-n", "i32: 4"},
        {"make()", "point: 8"},
        {"nothing", "ref func(): 16"},
        {"ptr(8)", "ptr: 8"},
        {"u8(5)", "u8: 1"},
        {"c ? small : 1", "u8: 1"},
        {"sizeof(p)", "u64: 8"},
        {"lengthof(s)", "u64: 8"},
        {"(i32[n])[4]", "i32: 4"},
        {"point { x = 1, y = 1 }", "point: 8"}
    }) {
        SCOPED_TRACE(value);
        EXPECT_EQ(describe_size(value), expected);
    }
}

TEST(size_of, in_expressions) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"u64 a = sizeof(p) * 2;", "(define a (= a (* (sizeof point) 2)))"},
        {"var a = sizeof(i32);", "(define a (= a (sizeof i32)))"},
        {"i32(sizeof(point)) + n;", "(+ i32((sizeof point)) n)"},
        {"items[sizeof(p)];", "(at items (sizeof point))"},
        {"sizeof(p) + small;", "(+ (sizeof point) u64(small))"},
        {"i32[sizeof(p)];", "(new owned i32[] (sizeof point))"},
        {"i32[n][sizeof(p)];", "(new owned i32[][8] n (sizeof point))"},
        {"i32[n][sizeof(p) / 2 - 1];", "(new owned i32[][3] n (- (/ (sizeof point) 2) 1))"},
        {"i32[n][][sizeof(p) << 1];", "(new owned i32[][][16] n)"},
        {"i32[n][1 << sizeof(u8)];", "(new owned i32[][2] n (<< 1 (sizeof u8)))"},
        {"fixed[sizeof(u16)];", "(at fixed (sizeof u16))"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(body), expected);
    }
}

TEST(size_of, errors) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"sizeof();", error("3:1", value_count)},
        {"sizeof(i32, i32);", error("3:1", value_count)},
        {"sizeof(p, n);", error("3:1", value_count)},
        {"sizeof;", error("3:1", unknown_token)},
        {"sizeof[0];", error("3:1", unknown_token)},
        {"sizeof(missing);", error("3:8", unknown_token)},
        {"sizeof(ref missing);", error("3:8", unknown_token)},
        {"sizeof(m);", error("3:8", unknown_token)},
        {"sizeof(var);", error("3:8", unknown_token)},
        {"sizeof(i32[n]);", error("3:12", not_constant)},
        {"sizeof(i32[0]);", error("3:12", "The size of an array must be at least 1.")},
        {"sizeof(pair);", error("3:8", "The generic arguments of this type are missing.")},
        {"sizeof(ref ptr point);", ""},
        {"sizeof(null);", error("3:8", "`null` has no type here, because nothing around it determines one.")},
        {"sizeof(c ? null : null);", error("3:10", "`null` has no type here, because nothing around it determines one.")},
        {"sizeof({ 1, 2 });", error("3:8", "The type of this array is not known here. Store it in a variable with a type first.")},
        {"sizeof({ x = 1 });", error("3:8", "The struct of this list is not known here. Write its name before the `{`.")},
        {"sizeof(nothing());", error("3:8", "This function does not return a value, so its result cannot be used.")},
        {"sizeof(p.z);", error("3:10", "This struct has no field or method with this name.")},
        {"sizeof(i32).x;", error("3:12", "This value has no members. Only structs have them.")},
        {"sizeof(i32)++;", ""},
        {"sizeof(<- p);", ""},
        {"sizeof(i32) = 5;", ""},
        {"u64 a = sizeof(a);", error("3:16", "This variable has no value yet, because its declaration has not run at this point.")},
        //it is not a literal, so it cannot take another type
        {"n + sizeof(p);", error("3:3", "`i32` and `u64` cannot be converted to the same type.")},
        {"fixed[sizeof(p)];", error("3:7", "This index is out of bounds.")},
        {"i32[n][sizeof(none)];", error("3:8", "The size of an array must be at least 1.")},
        {"items[sizeof(p) - 100];", error("3:17", "The result of this calculation does not fit in the type `u64`.")},
        {"items[sizeof(p) / 0];", error("3:17", "Division by zero.")}
    }) {
        SCOPED_TRACE(body);

        if (expected.empty()) {
            EXPECT_FALSE(describe(body).starts_with("(")) << describe(body);
        } else {
            EXPECT_EQ(describe(body), expected);
        }
    }

    expect_errors("module m { private struct a { } }\nfunc f() { sizeof(m::a); }", "2:19 `m::a` is private, so it can only be used inside the module `m`.\n");
    //the type of the variable has already been reported
    expect_errors("func f() { missing a; sizeof(a); }", "1:12 " + std::string(unknown_token) + "\n1:30 " + std::string(unknown_token) + "\n");
}

TEST(size_of, generic_code) {
    parsed_source source("struct pair<A, B> { A a; B b; } func f<T>(T x, T[] y) { sizeof(T); sizeof(x); sizeof(ref T); sizeof(pair<T, T>); sizeof(y[0]); sizeof(T[2]); } func g(u8[] a, string[] b) { f(a[0], a); f(b[0], b); }");
    ASSERT_EQ(source.describe_errors(), "");

    const auto get_sizes = [&source](const std::string_view path) {
        std::string sizes;

        for (const auto &node : *source.get_function(path)->ast) {
            sizes += (sizes.empty() ? "" : " ") + std::to_string(node.measured_type->get_size());
        }

        return sizes;
    };

    EXPECT_EQ(get_sizes("f<u8>"), "1 1 16 2 1 2");
    EXPECT_EQ(get_sizes("f<string>"), "16 16 16 32 16 32");
    EXPECT_EQ(describe_function(source.get_function("f")), "(sizeof T) (sizeof T) (sizeof ref T) (sizeof pair<T, T>) (sizeof T) (sizeof T[2])");

    //the type of the result does not depend on the generic parameter
    expect_errors("func f<T>(T x) { sizeof(x.y).z; }", "1:29 This value has no members. Only structs have them.\n");
    expect_errors("func f<T>(T x) { sizeof(x.y); }\nfunc g() { f(5); }", "2:12 `f<i64>` cannot be used: This value has no members. Only structs have them (1:26).\n");
}

//see /docs/language/types/arrays.md#arrays
TEST(size_of, in_the_size_of_an_array) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"u8[sizeof(point)] a;", "u8[8]"},
        {"u8[sizeof(p)] a;", "u8[8]"},
        {"u8[sizeof(node)] a;", "u8[16]"},
        {"u8[sizeof(::node)] a;", "u8[4]"},
        {"u8[sizeof(i32[3]) * 2 + 1] a;", "u8[25]"},
        {"u8[(sizeof(p) - 4) / 2][sizeof(u8)] a;", "u8[2][1]"},
        {"u8[sizeof(u8[sizeof(p)])] a;", "u8[8]"},
        {"pair<u8[sizeof(p)], i32> a;", "pair<u8[8], i32>"},
        {"u8 a1; u8[sizeof(a1)] a;", "u8[1]"},
        {"ref i32[sizeof(p)] a;", "ref i32[8]"}
    }) {
        SCOPED_TRACE(body);
        parsed_source source(shade::cstring((std::string(declarations) + "\nfunc f" + std::string(parameters) + " {\n" + std::string(body) + " }").c_str()));
        EXPECT_EQ(source.describe_errors(), "");
        EXPECT_EQ(describe_type(source.get_function("f")->variables.back().type_declaration), expected);
    }

    parsed_source source("u8[sizeof(point)] a; struct point { i32 x; } func f(u8[sizeof(point)] b, ref func(u8[sizeof(point) * 2]) c) -> u8[sizeof(ref point)] { return d(); } func d() -> u8[16] { return { }; } if (true) { u8[sizeof(a)] e; }");
    EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
    EXPECT_EQ(describe_variables(source.get_module("")), "u8[4] a;");
    EXPECT_EQ(describe_signature(source.get_function("f")), "(u8[4] b, ref func(u8[8]) c) -> u8[16]");
    EXPECT_EQ(describe_type(source.get_module("")->variables.back().type_declaration), "u8[4]");
}

TEST(size_of, invalid_sizes_of_an_array) {
    constexpr std::string_view only_types = "Only a type can be used in this `sizeof`. The types of variables are not all known here, so an expression is not supported yet.";

    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"u8[sizeof(none)] a;", error("3:4", "The size of an array must be at least 1.")},
        {"u8[sizeof(p) - 8] a;", error("3:4", "The size of an array must be at least 1.")},
        {"u8[sizeof(p) - 9] a;", error("3:14", "The result of this calculation does not fit in the type `u64`.")},
        {"u8[sizeof(missing)] a;", error("3:11", unknown_token)},
        {"u8[sizeof()] a;", error("3:4", value_count)},
        {"u8[sizeof] a;", error("3:4", not_constant)},
        {"u8[sizeof(p) + n] a;", error("3:16", not_constant)},
        {"u8[sizeof(p] a;", ""}
    }) {
        SCOPED_TRACE(body);

        if (expected.empty()) {
            EXPECT_FALSE(describe(body).starts_with("(")) << describe(body);
        } else {
            EXPECT_EQ(describe(body), expected);
        }
    }

    expect_errors("struct a { u8[sizeof(5)] x; }", error("1:22", only_types));
    expect_errors("i32 n; func f(i32 a, u8[sizeof(n)] b) { }", error("1:32", only_types));
    expect_errors("i32 n; u8[sizeof(n)] a;", error("1:18", only_types));
    expect_errors("func f() -> u8[sizeof(missing)] { return { }; }", error("1:23", only_types));
}

//see /docs/compiler/parser/definitions.md#sizes-that-are-needed-early
TEST(size_of, in_the_type_of_a_field) {
    parsed_source source(R"(
        struct first { u8[sizeof(second)] a; i32 b; }
        struct second { third c; u8 d; }
        struct third { u8[sizeof(box<i64>)] e; }
        struct box<T> { T f; u8[sizeof(fourth)] g; u8 h; }
        struct fourth { u8[sizeof(ref fourth)] i; u8[sizeof(fourth[])] j; ref fourth k; first[] l; }
        struct outer { box<first> m; u8[sizeof(box<first>)] n; }
        module m { struct inner { u8[sizeof(outer)] o; u8[sizeof(other)] p; } struct other { i16 q; } }
    )");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_fields(source, "fourth"), "u8[16] u8[16] ref fourth first[]: 64");
    EXPECT_EQ(describe_fields(source, "box<i64>"), "i64 u8[64] u8: 80");
    EXPECT_EQ(describe_fields(source, "third"), "u8[80]: 80");
    EXPECT_EQ(describe_fields(source, "second"), "third u8: 81");
    EXPECT_EQ(describe_fields(source, "first"), "u8[81] i32: 88");
    EXPECT_EQ(describe_fields(source, "box<first>"), "first u8[64] u8: 156");
    EXPECT_EQ(describe_fields(source, "outer"), "box<first> u8[156]: 312");
    EXPECT_EQ(describe_fields(source, "m::inner"), "u8[312] u8[2]: 314");
}

TEST(size_of, size_that_depends_on_itself) {
    const std::string depends_on_itself = " The size of this type is needed to determine that same size.\n";

    for (const auto &[code, errors] : std::vector<std::pair<std::string_view, std::string>>{
        {"struct a { u8[sizeof(a)] x; }", "1:15" + depends_on_itself},
        {"struct a { i32 y; u8[sizeof(a[2])] x; }", "1:22" + depends_on_itself},
        {"struct a { u8[sizeof(b)] x; } struct b { a y; }", "1:15" + depends_on_itself},
        {"struct b { a y; } struct a { u8[sizeof(b)] x; }", "1:33" + depends_on_itself},
        {"struct a { u8[sizeof(b)] x; } struct b { u8[sizeof(a)] y; }", "1:45" + depends_on_itself},
        {"struct a { u8[sizeof(box<a>)] x; } struct box<T> { T y; }", "1:15" + depends_on_itself},
        {"struct box<T> { T x; u8[sizeof(box<i32>)] y; }", "1:25" + depends_on_itself},
        //an ordinary error is still reported once, also if the struct is needed early
        {"struct a { u8[sizeof(b)] x; } struct b { i32 y; missing z; }", "1:49 Expected a type and a name, but this is not a known type.\n"},
        {"struct a { u8[sizeof(b)] x; } struct b { b y; i32 z; }", "1:44 A struct cannot contain itself, because its size would be infinite. Use a reference, a pointer or a dynamic array instead.\n"},
        {"struct a { u8[sizeof(b)] x; } struct b { u8[0x7FFFFFFFFFFFFFF0] y; u8[0x7FFFFFFFFFFFFFF0] z; }", "1:38 This struct is too large.\n"}
    }) {
        SCOPED_TRACE(code);
        const parsed_source source(code);
        EXPECT_EQ(source.describe_errors(), errors);
    }

    //what is left after the error still has a layout
    parsed_source source("struct a { i32 z; u8[sizeof(b)] x; } struct b { a y; u8 w; }");
    EXPECT_EQ(describe_fields(source, "a"), "i32 <invalid type>: 4");
    EXPECT_EQ(describe_fields(source, "b"), "a u8: 8");
}

//see /docs/compiler/parser/definitions.md#default-values-with-a-list
TEST(size_of, default_values) {
    parsed_source source("struct a { u64 size = sizeof(a); u64 other = sizeof(b) * 2; u64[2] list = { sizeof(b), sizeof(ref a) }; } struct b { i32 x; } func f(u64 size = sizeof(a), u8[] buffer := u8[sizeof(b)]) { }");
    ASSERT_EQ(source.describe_errors(), "");
    const auto &fields = source.context.get_program_structure().get_type_definition("a")->fields;
    EXPECT_EQ(describe_node(*fields[0].variable_expression), "(sizeof a)");
    EXPECT_EQ(describe_node(*fields[1].variable_expression), "(* (sizeof b) 2)");
    EXPECT_EQ(describe_node(*fields[2].variable_expression), "u64[2]{(sizeof b) (sizeof ref a)}");
    EXPECT_EQ(describe_signature(source.get_function("f")), "(u64 size = (sizeof a), u8[] buffer = (new owned u8[] (sizeof b)))");

    //only the type of another parameter or field is used, see /docs/language/functions.md#default-values
    parsed_source names("struct a { u64 y = sizeof(x); i32 x; u64 z = sizeof(z); } struct b<T> { T x; u64 y = sizeof(x); } b<i16> c; func f(i32 x, u64 y = sizeof(x)) { }");
    ASSERT_EQ(names.describe_errors(), "");
    const auto &names_structure = names.context.get_program_structure();
    EXPECT_EQ(describe_node(*names_structure.get_type_definition("a")->fields[0].variable_expression), "(sizeof i32)");
    EXPECT_EQ(describe_node(*names_structure.get_type_definition("a")->fields[2].variable_expression), "(sizeof u64)");
    EXPECT_EQ(describe_node(*names_structure.get_type_definition("b<i16>")->fields[1].variable_expression), "(sizeof i16)");
    EXPECT_EQ(describe_signature(names.get_function("f")), "(i32 x, u64 y = (sizeof i32))");

    //the value itself still cannot be used
    expect_errors("struct a { i32 x; i32 y = x; }", error("1:27", not_constant));
    expect_errors("func f(i32 x, i32 y = x) { }", error("1:23", not_constant));
    expect_errors("struct a { i32 x; u64 y = sizeof(x) + x; }", error("1:39", not_constant));

    parsed_source generic("struct a<T> { u64 size = sizeof(T); } func f<T>(T x, u64 y = sizeof(T)) { } a<i32> b; f(5);");
    EXPECT_EQ(generic.describe_errors(), "");
    EXPECT_EQ(describe_node(*generic.context.get_program_structure().get_type_definition("a<i32>")->fields[0].variable_expression), "(sizeof i32)");
    EXPECT_EQ(describe_signature(generic.get_function("f<i64>")), "(i64 x, u64 y = (sizeof i64))");
}

//see /docs/language/generics/using-parameters.md#sizes-that-depend-on-a-generic-parameter
TEST(size_of, sizes_that_depend_on_a_generic_parameter) {
    parsed_source source(R"(
        struct pair<A, B> { A a; B b; }
        struct buffer<T> { u8[sizeof(T) * 2] data; T[sizeof(T)] items; u8[sizeof(ref T)] address; u8[sizeof(pair<T, u8>)] both; }
        func g<T>(u8[sizeof(T)] x) -> u8[sizeof(T) + 1] { u8[sizeof(T) + 1] y; return y; }
        func h<T>(T[sizeof(T)] x) { }
        func k<T>(T x, i32 n) { u8[sizeof(T)] y; i32[sizeof(x)] z; i32[n][sizeof(T)]; }
        func m<T>(ref func(u8[sizeof(pair<T, T>)]) f) { }
        func use(u8[8] value) { }
        buffer<i32> a;
        buffer<f64> b;
        u8[4] c;
        i32[4] d;
        g<i32>(c);
        h(d);
        k(5, 2);
        m<i32>(use);
    )");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_fields(source, "buffer", 1), "u8[(sizeof(T) * 2)] T[sizeof(T)] u8[16] u8[sizeof(pair<T, u8>)]: 16");
    EXPECT_EQ(describe_fields(source, "buffer<i32>"), "u8[8] i32[4] u8[16] u8[8]: 48");
    EXPECT_EQ(describe_fields(source, "buffer<f64>"), "u8[16] f64[8] u8[16] u8[16]: 112");
    EXPECT_EQ(describe_signature(source.get_function("g")), "<T>(u8[sizeof(T)] x) -> u8[(sizeof(T) + 1)]");
    EXPECT_EQ(describe_signature(source.get_function("g<i32>")), "(u8[4] x) -> u8[5]");
    EXPECT_EQ(describe_signature(source.get_function("h<i32>")), "(i32[4] x)");
    EXPECT_EQ(describe_signature(source.get_function("m<i32>")), "(ref func(u8[8]) f)");
    EXPECT_EQ(describe_function(source.get_function("k")), "(define y) (define z) (new owned i32[][sizeof(T)] n (sizeof T))");
    EXPECT_EQ(describe_function(source.get_function("k<i64>")), "(define y) (define z) (new owned i32[][8] n (sizeof i64))");

    const auto *const instance = source.get_function("k<i64>");
    EXPECT_EQ(describe_type(instance->variables[0].type_declaration), "u8[8]");
    EXPECT_EQ(describe_type(instance->variables[1].type_declaration), "i32[8]");
}

TEST(size_of, invalid_sizes_that_depend_on_a_generic_parameter) {
    expect_errors("func g<T>(u8[sizeof(T)] x) { }\nfunc f() { u8[4] a; g(a); }", "2:21 The generic argument `T` cannot be derived from this call.\n");
    //with several functions, the size is compared after the arguments have been filled in
    expect_errors("func g<T>(u8[sizeof(T)] x) { }\nfunc g<T>(u16[sizeof(T)] x) { }\nfunc f() { u8[8] a; g<i32>(a); }", "3:21 None of the functions with this name accepts these arguments.\n");
    expect_errors("func g<T>(u8[sizeof(T)] x) { }\nfunc g<T>(u16[sizeof(T)] x) { }\nfunc f() { u8[4] a; g<i32>(a); }", "");
    expect_errors("struct box<T> { u8[sizeof(T) - 4] x; }\nbox<i32> a;", "2:1 `box<i32>` cannot be used: The size of an array must be at least 1 (1:17).\n");
    expect_errors("struct box<T> { u8[sizeof(T) - 8] x; }\nbox<i32> a;", "2:1 `box<i32>` cannot be used: The result of this calculation does not fit in the type `u64` (1:30).\n");
    expect_errors("struct box<T> { T x; u8[sizeof(box<T>)] y; }\nbox<i32> a;", "2:1 `box<i32>` cannot be used: The size of this type is needed to determine that same size (1:25).\n");
    expect_errors("func g<T>(u8[sizeof(T)] x) { }\nstruct none { }\nfunc f() { u8[1] a; g<none>(a); }", "3:21 The size of an array must be at least 1.\n");

    //a type that is only known in an instance gives no error in the template
    parsed_source unknown("func g<T>(T x) { u8[sizeof(x.y)] a; }");
    EXPECT_EQ(unknown.describe_errors(), "");
    EXPECT_EQ(describe_type(unknown.get_function("g")->variables[0].type_declaration), "u8[sizeof(?)]");
    expect_errors("func g<T>(T x) { u8[sizeof(x.y)] a; }\nfunc f() { g(5); }", "2:12 `g<i64>` cannot be used: This value has no members. Only structs have them (1:29).\n");

    //two such sizes are the same if the same calculation is written
    expect_errors("func f<T>(T x, u8[sizeof(T)] y) { }\nfunc f<U>(U x, u8[sizeof(U)] y) { }", "2:6 A function with this name and the same parameter types already exists.\n");
    expect_errors("func f<T>(T x, u8[sizeof(T)] y) { }\nfunc f<T>(T x, u8[sizeof(T) * 2] y) { }", "");
    expect_errors("func f<T>(T x, u8[sizeof(T) * 2] y) { }\nfunc f<T>(T x, u8[2 * sizeof(T)] y) { }", "");
}
