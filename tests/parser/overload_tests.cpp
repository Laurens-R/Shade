//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_expression.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

static constexpr std::string_view no_match = "None of the functions with this name accepts these arguments.";
static constexpr std::string_view ambiguous = "Several functions with this name match these arguments equally well.";

struct overload_case {
    std::string_view expression;
    /// The declaration of the function that must be chosen, or the message of the only error.
    std::string_view expected;
};

/// The declaration of the function that the first statement of `test` calls, or the only error in the source.
static std::string describe_choice(const std::string_view definitions, const std::string_view parameters, const std::string_view expression) {
    parsed_source source(shade::cstring((std::string(definitions) + " func test" + parameters + " { " + expression + "; }").c_str()));

    if (!source.context.get_errors().empty()) {
        return get_only_error_message(source);
    }

    const auto &node = source.get_function("test")->ast->at(0);

    return node.related_function_definition == nullptr ? "<unknown>" : describe_declaration(node.related_function_definition);
}

static void expect_choices(const std::string_view definitions, const std::string_view parameters, const std::vector<overload_case> &cases) {
    for (const auto &[expression, expected] : cases) {
        SCOPED_TRACE(std::string(definitions) + " " + expression);
        EXPECT_EQ(describe_choice(definitions, parameters, expression), expected);
    }
}

//the examples in /docs/language/functions.md#overloading
TEST(overloads, best_conversion) {
    expect_choices("func show(i32 value) { } func show(i64 value) { }", "(i16 b, i32 c)", {
        {"show(10)", "(i64 value)"}, {"show(b)", ambiguous}, {"show(c)", "(i32 value)"}
    });
    expect_choices("func print(i32 value) { } func print(string value) { }", "(f64 f, bool t, string s, ref i32 r, i32[] n)", {
        {"print(10)", "(i32 value)"}, {"print(f)", "(i32 value)"}, {"print(1.5)", "(string value)"}, {"print(t)", "(i32 value)"},
        {"print(s)", "(string value)"}, {"print(null)", "(string value)"}, {"print(r)", "(i32 value)"}, {"print(n)", no_match}
    });
}

TEST(overloads, level_of_a_conversion) {
    const std::string parameters = "(i32 a, i64 b, u8 c, f32 f, f64 d, bool t, string s)";
    //an i64 does not always fit in an f64, so that is as good as any other conversion between numbers
    expect_choices("func g(f64 x) { } func g(bool x) { }", parameters, {
        {"g(a)", "(f64 x)"}, {"g(f)", "(f64 x)"}, {"g(b)", ambiguous}, {"g(5)", "(f64 x)"}, {"g(s)", "(bool x)"}
    });
    expect_choices("func g(f32 x) { } func g(bool x) { }", parameters, {{"g(c)", "(f32 x)"}, {"g(a)", ambiguous}, {"g(d)", ambiguous}, {"g(1.5)", "(f32 x)"}});
    expect_choices("func g(u8 x) { } func g(string x) { }", parameters, {{"g(5)", "(u8 x)"}, {"g(300)", "(string x)"}, {"g(a)", "(string x)"}});
}

TEST(overloads, several_arguments) {
    const std::string definitions = "func g(i32 a, i64 b) { } func g(i64 a, i32 b) { } func g(string a, string b) { } func g(i32 a) { }";
    expect_choices(definitions, "(i32 a, i64 b, string s)", {
        {"g(a, b)", "(i32 a, i64 b)"}, {"g(b, a)", "(i64 a, i32 b)"}, {"g(a, a)", ambiguous}, {"g(s, a)", "(string a, string b)"},
        {"g(a)", "(i32 a)"}, {"g()", no_match}, {"g(a, a, a)", no_match}, {"g(s)", no_match}
    });

    //neither is better than the other, so it makes no difference that one of them is generic
    expect_choices("func g(i64 a, i32 b) { } func g<T>(T a, i64 b) { }", "(i32 a)", {{"g(a, a)", ambiguous}});
}

//see /docs/language/functions.md#default-values
TEST(overloads, default_values) {
    expect_choices("func g(i32 a, i32 b = 1) { } func g(i64 a) { }", "(i32 a)", {
        {"g(a)", "(i64 a)"}, {"g(a, a)", "(i32 a, i32 b = 1)"}, {"g()", no_match}
    });
}

//see /docs/language/functions.md#passing-arguments
TEST(overloads, references) {
    expect_choices("func g(ref i64 x) { } func g(const ref string x) { }", "(i32 a, i64 b, ref i64 r, string s)", {
        {"g(a)", "(const ref string x)"}, {"g(b)", "(ref i64 x)"}, {"g(r)", "(ref i64 x)"}, {"g(s)", "(const ref string x)"}
    });
    expect_choices("func g(ref i64 x) { } func g(ptr f64 x) { }", "(i32 a)", {{"g(a)", no_match}, {"g(null)", ambiguous}});
    expect_choices("struct point { } func g(point x) { } func g(i32 x) { }", "(point p, ref point r)", {{"g(p)", "(point x)"}, {"g(r)", "(point x)"}, {"g(null)", no_match}});
}

//see /docs/language/types/references.md#pointers-to-pointers
TEST(overloads, pointers_to_pointers) {
    const std::string parameters = "(ptr i32 p, const ptr i32 c, ptr ptr i32 pp, const ptr ptr i32 cc, ptr i64 other, i32 n, holder h, const holder k, ptr i32[] items)";
    const std::string definitions = "struct holder { ptr i32 value; } func find() -> ptr i32 { return null; } func find_all() -> ptr ptr i32 { return null; } struct point { } ";

    expect_choices(definitions + "func g(ptr ptr i32 x) { } func g(point x) { }", parameters, {
        {"g(p)", "(ptr ptr i32 x)"}, {"g(pp)", "(ptr ptr i32 x)"}, {"g(pp[0])", "(ptr ptr i32 x)"}, {"g(h.value)", "(ptr ptr i32 x)"}, {"g(items[0])", "(ptr ptr i32 x)"}, {"g(find_all())", "(ptr ptr i32 x)"}, {"g(null)", "(ptr ptr i32 x)"},
        {"g(5)", "(ptr ptr i32 x)"}, {"g(ptr(5))", "(ptr ptr i32 x)"},
        {"g(n)", no_match}, {"g(c)", no_match}, {"g(cc)", no_match}, {"g(cc[0])", no_match}, {"g(k.value)", no_match}, {"g(other)", no_match}, {"g(find())", no_match}, {"g(items)", no_match}
    });
    expect_choices(definitions + "func g(const ptr ptr i32 x) { } func g(point x) { }", parameters, {{"g(c)", "(const ptr ptr i32 x)"}, {"g(cc)", "(const ptr ptr i32 x)"}, {"g(k.value)", "(const ptr ptr i32 x)"}, {"g(p)", "(const ptr ptr i32 x)"}});
    expect_choices(definitions + "func g(ptr ptr ptr i32 x) { } func g(point x) { }", parameters, {{"g(pp)", "(ptr ptr ptr i32 x)"}, {"g(p)", no_match}});

    //without an index, there is no value
    expect_choices(definitions + "func g(ptr i32 x) { } func g(i32 x) { }", parameters, {{"g(pp)", no_match}, {"g(pp[0])", ambiguous}});
    expect_choices(definitions + "func g(bool x) { } func g(string x) { }", parameters, {{"g(pp)", "(bool x)"}});
    //as for an `i32` with an `i32` and a `ptr i32` parameter
    expect_choices(definitions + "func g(ptr i32 x) { } func g(ptr ptr i32 x) { }", parameters, {{"g(p)", ambiguous}, {"g(pp)", "(ptr ptr i32 x)"}, {"g(n)", "(ptr i32 x)"}});
}

//see /docs/language/generics/arguments.md#combining-modifiers
TEST(overloads, generic_pointers_to_pointers) {
    const std::string parameters = "(ptr i32 p, ptr ptr i32 pp, ptr ptr ptr i32 ppp)";

    expect_choices("func g<T>(ptr T x) { } func g(string x) { }", parameters, {{"g(p)", "<T>(ptr T x)"}, {"g(pp)", "<T>(ptr T x)"}});
    expect_choices("func g<T>(ptr T x) { } func g<T>(ptr ptr T x) { }", parameters, {{"g(pp)", "<T>(ptr ptr T x)"}, {"g(ppp)", "<T>(ptr ptr T x)"}});
    expect_errors("struct box<T> { ptr T value; } func f(box<ptr i32> a, ptr ptr i32 b) { a.value := b; a.value[0][0] = 5; }", "");
    expect_errors("func g<T>(ptr T a) -> T { return a[0]; } func f(ptr ptr i32 a) { ptr i32 b := g(a); }", "");
}

//see /docs/language/types/conversions.md#texts-of-c
TEST(overloads, texts_of_c) {
    const std::string parameters = "(string s, ptr u8 raw, const ptr u8 fixed, ptr i8 other, const string c)";

    expect_choices("func g(string x) { } func g(bool x, bool y) { }", parameters, {{"g(raw)", no_match}, {"g(fixed)", no_match}, {"g(raw[0])", "(string x)"}, {"g(string(raw))", "(string x)"}, {"g(other)", "(string x)"}});
    expect_choices("func g(const ref string x) { } func g(bool x, bool y) { }", parameters, {{"g(raw)", no_match}, {"g(s)", "(const ref string x)"}});

    //see /docs/language/types/references.md#the-bare-address-of-a-string-or-array
    expect_choices("func g(ptr u8 x) { } func g(bool x, bool y) { }", parameters, {{"g(ptr(s))", no_match}, {"g(ptr(c))", no_match}, {"g(ptr(\"a\"))", no_match}, {"g(s)", no_match}});
    expect_choices("func g(const ptr u8 x) { } func g(bool x, bool y) { }", parameters, {{"g(ptr(c))", "(const ptr u8 x)"}, {"g(ptr(\"a\"))", "(const ptr u8 x)"}, {"g(ptr(s))", "(const ptr u8 x)"}});
}

//see /docs/language/functions.md#passing-arguments
TEST(overloads, constant_for_a_reference) {
    const std::string parameters = "(i64 a, const i64 b, const ref i64 c, const point p, const ref point q, point s, const i64[] n, const box<i64> x)";
    const std::string types = "struct point { i64 x; ref i64 r; } struct box<T> { T value; } func find() -> const ref i64 { } ";

    //a constant can only be used for the second function
    expect_choices(types + "func g(ref i64 x) { } func g(const ref i64 y) { }", parameters, {
        {"g(a)", ambiguous}, {"g(b)", "(const ref i64 y)"}, {"g(c)", "(const ref i64 y)"}, {"g(p.x)", "(const ref i64 y)"}, {"g(q.x)", "(const ref i64 y)"},
        {"g(n[0])", "(const ref i64 y)"}, {"g(x.value)", "(const ref i64 y)"}, {"g(find())", "(const ref i64 y)"}, {"g(s.x)", ambiguous}
    });
    expect_choices(types + "func g(ptr i64 x) { } func g(const ptr i64 y) { }", parameters, {{"g(a)", ambiguous}, {"g(b)", "(const ptr i64 y)"}, {"g(p.x)", "(const ptr i64 y)"}});
    expect_choices(types + "func g(ref i64 x) { } func g(ptr i64[] x) { }", parameters, {{"g(a)", "(ref i64 x)"}, {"g(b)", no_match}, {"g(p.x)", no_match}, {"g(n)", no_match}});

    //a reference in a constant struct refers to something that is not a part of it
    expect_choices(types + "func g(ref i64 x) { } func g(string x) { }", parameters, {{"g(p.r)", "(ref i64 x)"}, {"g(b)", "(string x)"}});
    //an ordinary parameter gets a copy
    expect_choices(types + "func g(i64 x) { } func g(ref i32 x) { }", parameters, {{"g(b)", "(i64 x)"}, {"g(p.x)", "(i64 x)"}});
}

//see /docs/language/functions.md#passing-arguments
TEST(overloads, temporary_value_for_a_reference) {
    const std::string parameters = "(i64 a, ref i64 r, string s, i64[] n)";
    const std::string functions = R"(
        struct point { i64 x; func me() -> ref point { return this; } }
        func number() -> i64 { } func find() -> ref i64 { } func make() -> point { } func text() -> string { } func items() -> i64[] { }
    )";

    expect_choices(functions + "func g(ref i64 x) { } func g(const ref i64 y) { }", parameters, {
        {"g(5)", "(const ref i64 y)"}, {"g(a + 1)", "(const ref i64 y)"}, {"g(-a)", "(const ref i64 y)"}, {"g(number())", "(const ref i64 y)"},
        {"g(make().x)", "(const ref i64 y)"},
        {"g(a)", ambiguous}, {"g(r)", ambiguous}, {"g(find())", ambiguous}, {"g(make().me().x)", ambiguous}, {"g(n[0])", ambiguous}, {"g(items()[0])", ambiguous}
    });
    expect_choices(functions + "func g(ref i64 x) { } func g(ref string x) { } func g(i64[] x) { }", parameters, {
        {"g(5)", no_match}, {"g(\"a\")", no_match}, {"g(s + s)", no_match}, {"g(text())", no_match}, {"g(items())", "(i64[] x)"}, {"g(s)", "(ref string x)"}, {"g(n)", "(i64[] x)"}
    });

    //a new struct value exists until the end of the block
    expect_choices(functions + "func g(ref point x) { } func g(i64 x) { }", parameters, {{"g(make())", "(ref point x)"}, {"g(make().me())", "(ref point x)"}});
    //a function can only be used through a reference
    expect_choices(functions + "func g(ref func() -> i64 x) { } func g(i64 x) { }", parameters, {{"g(number)", "(ref func() -> i64 x)"}});
}

//see /docs/language/types/arrays.md#ownership
TEST(overloads, lending_an_array) {
    const std::string parameters = "(i32[] n, owned i32[] o, const i32[] c, i32[3] v, const i32[3] w, owned ref node[] a, owned (ref node)[] b, owned i32[][] r)";
    const std::string functions = "struct node { i32 x; } func items() -> i32[] { return null; } func made() -> owned i32[] { return null; } func g(string x) { } ";

    expect_choices(functions + "func g(i32[] x) { }", parameters, {
        {"g(n)", "(i32[] x)"}, {"g(o)", "(i32[] x)"}, {"g(v)", "(i32[] x)"}, {"g(r[0])", "(i32[] x)"}, {"g(items())", "(i32[] x)"}, {"g(made())", "(i32[] x)"}, {"g(i32[2])", "(i32[] x)"}, {"g({ 1 })", "(i32[] x)"},
        {"g(c)", no_match}, {"g(w)", no_match}, {"g(<- o)", no_match}, {"g(<- { 1 })", no_match}, {"g(r)", no_match}
    });
    expect_choices(functions + "func g(const i32[] x) { }", parameters, {{"g(n)", "(const i32[] x)"}, {"g(o)", "(const i32[] x)"}, {"g(c)", "(const i32[] x)"}, {"g(w)", "(const i32[] x)"}});
    //an array that has an owner must be moved
    expect_choices(functions + "func g(owned i32[] x) { }", parameters, {
        {"g(<- o)", "(owned i32[] x)"}, {"g(i32[2])", "(owned i32[] x)"}, {"g({ 1 })", "(owned i32[] x)"}, {"g(made())", "(owned i32[] x)"},
        {"g(o)", no_match}, {"g(n)", no_match}, {"g(<- n)", no_match}, {"g(v)", no_match}, {"g(items())", no_match}
    });
    //something that is owned by the array could otherwise be replaced
    expect_choices(functions + "func g(ref node[] x) { }", parameters, {{"g(a)", no_match}, {"g(b)", "(ref node[] x)"}});
    expect_choices(functions + "func g(const ref node[] x) { }", parameters, {{"g(a)", "(const ref node[] x)"}, {"g(b)", "(const ref node[] x)"}});
    expect_choices(functions + "func g(i32[][] x) { }", parameters, {{"g(r)", no_match}});
    expect_choices(functions + "func g(const i32[][] x) { }", parameters, {{"g(r)", "(const i32[][] x)"}});
}

//see /docs/language/generics/arguments.md#combining-modifiers
TEST(overloads, generic_function_with_an_array) {
    const std::string parameters = "(i32[] n, owned i32[] o, const i32[] c, i32[3] v, owned ref node[] a, owned (ref node)[] b, owned i32[][] r)";
    const auto get_instance = [&parameters](const std::string &function, const std::string &call) {
        parsed_source source(("struct node { i32 x; } " + function + " func f" + parameters + " { " + call + "; }").c_str());
        return source.context.get_errors().empty() ? source.get_function("f")->ast->at(0).related_function_definition->name.to_std_string() : source.describe_errors();
    };

    for (const auto &[function, call, expected] : std::vector<std::tuple<std::string, std::string, std::string>>{
        {"func g<T>(T[] x) { }", "g(n)", "g<i32>"}, {"func g<T>(T[] x) { }", "g(o)", "g<i32>"}, {"func g<T>(T[] x) { }", "g(v)", "g<i32>"}, {"func g<T>(T[] x) { }", "g(b)", "g<ref node>"}, {"func g<T>(T[] x) { }", "g(r[0])", "g<i32>"},
        {"func g<T>(const T[] x) { }", "g(c)", "g<i32>"}, {"func g<T>(const T[] x) { }", "g(n)", "g<i32>"},
        {"func g<T>(owned T[] x) { }", "g(<- o)", "g<i32>"}, {"func g<T>(owned T[] x) { }", "g(i32[2])", "g<i32>"}, {"func g<T>(owned T[] x) { }", "g(<- a)", "g<owned ref node>"},
        {"func g<T>(ref T x) { }", "g(n)", "g<i32[]>"}
    }) {
        SCOPED_TRACE(function + " " + call);
        EXPECT_EQ(get_instance(function, call), expected);
    }
}

//an integer literal is a raw address, and a character literal is not, see /docs/language/types/references.md#raw-addresses
TEST(overloads, literal_for_a_pointer) {
    expect_choices("func g(ptr i64 x) { } func g(ref i64 x) { }", "()", {{"g(5)", "(ptr i64 x)"}, {"g(0xFF)", "(ptr i64 x)"}});

    for (const std::string type : {"ptr i32", "ptr f64", "ptr point", "const ptr i32", "const ptr point"}) {
        expect_choices("struct point { } func g(" + type + " x) { } func g(ref i64 x) { }", "()", {
            {"g(5)", ("(" + type + " x)").c_str()}, {"g(0xFFFFFFFFFFFFFFFF)", ("(" + type + " x)").c_str()}, {"g('a')", no_match}, {"g(18446744073709551616)", no_match}
        });
    }
}

//an address is the last choice, see /docs/language/functions.md#overloading
TEST(overloads, level_of_an_address) {
    for (const std::string type : {"i64", "i32", "f32", "bool", "string"}) {
        expect_choices("struct point { } func g(" + type + " x) { } func g(ptr point x) { } func g(ptr i64 x) { }", "(ptr point p)", {{"g(5)", ("(" + type + " x)").c_str()}, {"g(p)", "(ptr point x)"}});
    }

    expect_choices("func g(ptr i32 x) { } func g(ptr i64 x) { }", "()", {{"g(5)", ambiguous}});
}

//an explicit conversion gives the argument its type, see /docs/language/functions.md#overloading
TEST(overloads, explicit_conversions) {
    expect_choices("func show(i32 value) { } func show(i64 value) { }", "(i16 b)", {{"show(i32(b))", "(i32 value)"}, {"show(i32(5))", "(i32 value)"}, {"show(u8(5))", ambiguous}});
    expect_choices("func g(ref i64 x) { } func g(const ref i64 y) { }", "(i32 a)", {{"g(i64(a))", "(const ref i64 y)"}, {"g(i64(5))", "(const ref i64 y)"}});
}

//see /docs/language/variables.md#zero-value
TEST(overloads, zero_values) {
    const std::string point = "struct point { } ";
    expect_choices("func g(i32 x) { } func g(i64 x) { } func g(string x) { }", "()", {{"g(i32())", "(i32 x)"}, {"g(string())", "(string x)"}, {"g(u8())", ambiguous}});
    //only a new struct value can be changed through a reference
    expect_choices(point + "func g(ref point x) { } func g(ref i64 x) { } func g(const ref i64 y) { }", "()", {{"g(point())", "(ref point x)"}, {"g(i64())", "(const ref i64 y)"}});
}

//see /docs/language/types/references.md#raw-addresses
TEST(overloads, raw_addresses) {
    const std::string parameters = "(i64 a, ptr i64 p)";

    for (const std::string type : {"ptr i64", "ptr point", "const ptr i32"}) {
        expect_choices("struct point { } func g(" + type + " x) { } func g(i64 x) { } func g(bool x) { } func g(string x) { }", parameters, {{"g(ptr(a + 1))", ("(" + type + " x)").c_str()}, {"g(ptr(5))", ("(" + type + " x)").c_str()}});
    }

    expect_choices("func g(ptr i32 x) { } func g(ptr i64 x) { }", parameters, {{"g(ptr(a))", ambiguous}, {"g(p)", "(ptr i64 x)"}});
    expect_choices("func g(i64 x) { } func g(ref i64 x) { }", parameters, {{"g(ptr(a))", no_match}});
    expect_choices("func g(i64 x) { } func g(bool x) { }", parameters, {{"g(ptr(a))", "(bool x)"}});
    expect_choices("func g<T>(T x, ptr T y) { } func g(string x) { }", parameters, {{"g(a, ptr(a))", "<T>(T x, ptr T y)"}});
}

//a calculated address needs `ptr(...)`, see /docs/language/functions.md#passing-arguments
TEST(overloads, temporary_value_for_a_pointer) {
    const std::string functions = "struct point { i64 x; } func number() -> i64 { } func make() -> point { } func find() -> ref i64 { } ";

    for (const std::string modifiers : {"ptr", "const ptr"}) {
        expect_choices(functions + "func g(" + modifiers + " i64 x) { } func g(ref bool x) { }", "(i64 a, ptr i64 p, point s)", {
            {"g(a + 1)", no_match}, {"g(1 + 1)", no_match}, {"g(-1)", no_match}, {"g(number())", no_match}, {"g(make().x)", no_match},
            {"g(a)", ("(" + modifiers + " i64 x)").c_str()}, {"g(p)", ("(" + modifiers + " i64 x)").c_str()}, {"g(s.x)", ("(" + modifiers + " i64 x)").c_str()}, {"g(find())", ("(" + modifiers + " i64 x)").c_str()}
        });
        expect_choices(functions + "func g(" + modifiers + " f64 x) { } func g(" + modifiers + " u8 x) { } func g(" + modifiers + " bool x) { }", "(string s, f64 d)", {
            {"g(1.5)", no_match}, {"g(\"a\")", no_match}, {"g(true)", no_match}, {"g(s + s)", no_match}, {"g(s)", no_match}, {"g(d)", ("(" + modifiers + " f64 x)").c_str()}
        });
        expect_choices(functions + "func g(" + modifiers + " point x) { } func g(ref bool x) { }", "()", {{"g(make())", ("(" + modifiers + " point x)").c_str()}});
    }
}

//see /docs/language/generics/calls.md#calling-a-generic-function
TEST(overloads, constant_for_a_generic_reference) {
    expect_choices("struct point { i64 x; } func g<T>(ref T x) { } func g(string x, i32 y) { }", "(i64 a, const i64 b, const point p)", {
        {"g(a)", "<T>(ref T x)"}, {"g(b)", "<T>(ref T x)"}, {"g(p.x)", "<T>(ref T x)"}, {"g(5)", no_match}
    });
}

//the examples in /docs/language/generics/calls.md#overloading
TEST(overloads, generic_functions) {
    expect_choices("func show(string s) { } func show<T>(T x) { }", "(string s)", {
        {"show(s)", "(string s)"}, {"show(\"a\")", "(string s)"}, {"show(5)", "<T>(T x)"}, {"show(null)", "(string s)"}
    });

    const std::string print = "struct box<T> { } func print<T>(T x) { } func print<T>(T[] x) { } func print<T>(box<T> x) { }";
    expect_choices(print, "(i32[] numbers, box<i32> b, string s)", {
        {"print(5)", "<T>(T x)"}, {"print(numbers)", "<T>(T[] x)"}, {"print(b)", "<T>(box<T> x)"}, {"print(s)", "<T>(T x)"}
    });
    expect_choices("func f<T>(T a, i32 b) { } func f<T>(i32 a, T b) { }", "(i32 x, string s)", {
        {"f(x, x)", ambiguous}, {"f(s, x)", "<T>(T a, i32 b)"}, {"f(x, s)", "<T>(i32 a, T b)"}, {"f(s, s)", no_match}
    });
    expect_choices("func f<T>(T a, T b) { } func f<A, B>(A a, B b) { }", "(i32 x, string s)", {{"f(x, x)", "<T>(T a, T b)"}, {"f(x, s)", "<A, B>(A a, B b)"}});
}

TEST(overloads, type_of_the_result) {
    parsed_source source("func g(i32 x) -> bool { } func g<T>(T[] x) -> T { } func f(i32 a, string[] b) { g(a); g(b); }");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    EXPECT_EQ(describe_type(*source.get_function("f")->ast->at(0).related_type_expression), "bool");
    EXPECT_EQ(describe_type(*source.get_function("f")->ast->at(1).related_type_expression), "string");
}

TEST(overloads, methods) {
    const std::string definitions = "struct c { func g(i32 x) { } func g(string x) { } private func g(c x) { } func h(i32 a) { g(a); this.g(this); } }";
    expect_choices(definitions, "(c v, i32 a, string s)", {
        {"v.g(a)", "(i32 x)"}, {"v.g(s)", "(string x)"}, {"v.g(v)", "This member is private, so it can only be used in the methods of its struct."}
    });

    parsed_source source(definitions.c_str());
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    EXPECT_EQ(describe_signature(source.get_function("c::h")->ast->at(0).related_function_definition), "(i32 x)");
    EXPECT_EQ(describe_signature(source.get_function("c::h")->ast->at(1).related_function_definition), "(c x)");
}

//the example in /docs/language/generics/calls.md#overloading
TEST(overloads, methods_that_become_the_same_in_an_instance) {
    parsed_source source(R"(
        struct box<T> { func set(T x) { } func set(i32 x) { } }
        func f(box<string> a, box<i32> b, i32 x, string s) { a.set(s); a.set(x); b.set(x); }
    )");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    const auto get_generic_method = [&source](const size_t index) { return source.get_function("f")->ast->at(index).related_function_definition->generic_function; };
    const auto methods = source.context.get_program_structure().get_function_definitions("box::set");
    ASSERT_EQ(methods.size(), 2);
    EXPECT_EQ(get_generic_method(0), methods[0]);
    EXPECT_EQ(get_generic_method(1), methods[1]);
    EXPECT_EQ(get_generic_method(2), methods[1]);

    //both are written with a generic parameter
    expect_choices("struct pair<A, B> { func set(A a, i32 b) { } func set(i32 a, B b) { } }", "(pair<i32, i32> p, i32 x)", {{"p.set(x, x)", ambiguous}});
}

//a body is only parsed for the overload that is used
TEST(overloads, used_method_of_an_instance) {
    const parsed_source source("struct box<T> { T value; func g(i32 x) -> T { return value + 1; } func g(string x) -> T { return value - 1; } } struct p { } func f(box<p> b, string s) { b.g(s); }");
    EXPECT_EQ(source.describe_errors(), "1:157 `box<p>::g` cannot be used: This operator cannot be used with the type `p` (1:98).\n");
}

//see /docs/language/modules.md#name-lookup
TEST(overloads, functions_of_different_modules_are_not_combined) {
    expect_errors("func g(i32[] x) { }\nmodule m { func g(i32 x) { } func g(string x) { }\nfunc f(i32[] a) { g(a); } }", "3:19 " + std::string(no_match) + "\n");
    expect_errors("func g(i32[] x) { }\nstruct c { func g(i32 x) { } func g(string x) { }\nfunc f(i32[] a) { g(a); } }", "3:19 " + std::string(no_match) + "\n");
    expect_choices("module m { func g(i32 x) { } } func g(string x) { } module m { func g(bool x) { } }", "(i32 a)", {{"m::g(a)", "(i32 x)"}, {"g(a)", "(string x)"}});
}

//see /docs/language/functions.md#functions-as-values
TEST(overloads, function_value) {
    const std::string_view message = "Several functions have this name, so it cannot be used as a value. Use a lambda that calls the right one.";
    expect_choices("func g(i32 x) { } func g(string x) { } func apply(ref func(i32) f) { }", "()", {{"apply(g)", message}, {"g", message}});
}

//see /docs/compiler/type-checker.md#choosing-a-function
TEST(overloads, generic_code) {
    const std::string definitions = "func g(i32 x) { } func g(string x) { } func g(i32 x, i32 y) { }";
    expect_choices(definitions, "<T>(T a, i32 b, i32[] n, string s)", {
        {"g(a)", "<unknown>"}, {"g(b)", "(i32 x)"}, {"g(a, b)", "(i32 x, i32 y)"}, {"g(n)", no_match}, {"g(a, b, b)", no_match}, {"g(a, n)", no_match}
    });
}

//see /docs/language/modules.md#name-conflicts
TEST(overloads, same_parameter_types) {
    const std::string message = " A function with this name and the same parameter types already exists.\n";
    expect_errors("func g(i32 a) { }\nfunc g(i32 b) -> bool { }", "2:6" + message);
    expect_errors("func g<T>(T a, ref T[] b) { }\nfunc g<U>(U a, ref U[] b) { }", "2:6" + message);
    expect_errors("struct c { func g() { }\nfunc g() { } }", "2:6" + message);
    expect_errors("module m { func g() { } }\nmodule m { func g() { } }", "2:17" + message);
    //the call uses the first one, so it gives no second error
    expect_errors("func g(i32 a) { }\nfunc g(i32 b) { }\nfunc f(i32 x) { g(x); }", "2:6" + message);

    for (const std::string_view code : {
        "func g(i32 a) { } func g(i64 a) { }", "func g(i32 a) { } func g(ref i32 a) { }", "func g<A, B>(A a, B b) { } func g<A, B>(B a, A b) { }",
        "func g<T>(T a, T b) { } func g<A, T>(A a, T b) { }", "func g() { } module m { func g() { } }", "struct c { func g() { } } func g() { }",
        "struct box<T> { func g(T x) { } func g(i32 x) { } } func f(box<i32> a) { }"
    }) {
        expect_errors(code, "");
    }
}

//the function with the error can be the one that was meant
TEST(overloads, function_with_an_invalid_signature) {
    parsed_source source("func g(missing a) { } func g(string a) { } func f(i32[] n, string s) { g(n); g(s); }");
    ASSERT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
    EXPECT_EQ(source.get_function("f")->ast->at(0).related_function_definition, nullptr);
    EXPECT_EQ(source.get_function("f")->ast->at(1).related_function_definition, nullptr);

    //the result is unknown, so using it gives no more errors. Every other error is still reported
    for (const std::string_view functions : {
        "func g(missing a) -> i32 { return 1; } func g(i32 a) -> string { return \"\"; }", "func g(i32 a) { } func g(i32 a, missing b) -> i32 { return 1; }",
        "func g<T>(missing a) -> T { return null; } func g(i32 a) { }", "func g(i32 a) { } func g() -> missing { }"
    }) {
        const auto code = std::string(functions) + "\nfunc f() { g(1).x; 1 + g(1); g(1, 2, 3); g(); g(\"a\"); i32 a = g(1); a = unknown; }";
        SCOPED_TRACE(code);
        parsed_source calls(code.c_str());
        EXPECT_EQ(calls.context.get_errors().size(), 2) << calls.describe_errors();
        EXPECT_EQ(describe_function(calls.get_function("f")), "g[1].x (+ 1 g[1]) g[1 2 3] g[] g[\"a\"] (define a (= a g[1])) <error>");
    }
}

//see /docs/language/functions.md#variable-arguments: a function that needs its `...` is only chosen if no other one matches
TEST(overloads, variable_arguments) {
    const std::string c_function = "@external_c(library = \"a\") ref func ";
    const std::string parameters = "(i32 a, i64 b, string s, ref func() h)";

    expect_choices(c_function + "g(string x, ...); func g(string x, string y) { } func g(string x, i32 y, i32 z = 1) { }", parameters, {
        {"g(s)", "(string x)"}, {"g(s, s)", "(string x, string y)"}, {"g(s, a, a)", "(string x, i32 y, i32 z = 1)"}, {"g(s, a, s)", "(string x)"}, {"g(s, a, a, a)", "(string x)"}, {"g()", no_match}
    });

    //only the parameters count for the ranking
    expect_choices(c_function + "g(i32 x, ...); " + c_function + "g(i64 x, ...);", parameters, {{"g(a, b)", "(i32 x)"}, {"g(b, a)", "(i64 x)"}, {"g(a)", "(i32 x)"}});
    expect_choices(c_function + "g(f64 x, ...); " + c_function + "g(i64 x, i64 y, ...);", parameters, {{"g(b, b, b)", "(i64 x, i64 y)"}});
    expect_choices(c_function + "g(i64 x, ...); " + c_function + "g(i64 x, i64 y, ...);", parameters, {{"g(b, b, b)", ambiguous}, {"g(b, b)", "(i64 x, i64 y)"}, {"g(b, s, b)", "(i64 x)"}});

    //a parameter with a default value takes an argument before the `...` does
    expect_choices(c_function + "g(string x, i32 y = 1, ...); func g() { }", parameters, {{"g(s)", "(string x, i32 y = 1)"}, {"g(s, a, s, b)", "(string x, i32 y = 1)"}, {"g(s, h, s)", no_match}});

    //`...` is not a difference
    expect_errors(c_function + "g(i32 a, ...); func g(i32 b) { }", "1:57 A function with this name and the same parameter types already exists.\n");

    //which one is called is only known in the instance
    parsed_source source(shade::cstring((c_function + "g(string x, ...); func g(string x, string[] y) { } func f<T>(T x) { g(\"\", x); } func h(string[] a) { f(a); f(1); }").c_str()));
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(source.get_function("f")->ast->at(0).related_function_definition, nullptr);
    EXPECT_FALSE(source.get_function("f<string[]>")->ast->at(0).related_function_definition->has_variable_arguments);
    EXPECT_TRUE(source.get_function("f<i64>")->ast->at(0).related_function_definition->has_variable_arguments);
}

//see /docs/compiler/parser/definitions.md#functions-with-the-same-name
TEST(overloads, many_functions_with_the_same_name) {
    std::string code;

    for (size_t index = 0; index < 40; ++index) {
        const auto number = std::to_string(index);
        code += "struct s" + number + " { i32 x; } func g(ref s" + number + " a, i32 b) -> i32 { return b; } ";
    }

    expect_errors(code + "func f(ref s30 a) -> i32 { return g(a, 5); }", "");
    expect_errors(code + "\nfunc g(ref s30 other, i32 c) { }", "2:6 A function with this name and the same parameter types already exists.\n");
    expect_errors(code + "\nfunc g(ref s30 other, i32 c, i32 d) { }", "");
}

TEST(overloads, methods_of_structs_with_the_same_path) {
    const std::string message = " A function with this name and the same parameter types already exists.\n";
    expect_errors("struct c { func g(i32 a) { } }\nstruct c<T> { func g(i32 a) { } }\nstruct c<T, U> { func g(i32 a) { } }", "");
    expect_errors("struct c { func g(i32 a) { } }\nstruct c<T> { func g(i32 a) { } func g(i32 b) { } }", "2:38" + message);
    expect_errors("struct c<T> { func g<U>(T a, U b) { } func g<V>(T a, V b) { } }", "1:44" + message);
    expect_errors("struct c<T> { func g<U>(T a, U b) { } func g<V>(V a, T b) { } }", "");
}
