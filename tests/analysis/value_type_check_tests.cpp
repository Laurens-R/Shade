//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "analyzed_source.hpp"

/// The statements are on the third line, after everything that they need.
static void expect_statement_errors(const std::string_view statements, const std::string_view errors) {
    expect_analysis_errors(std::format("struct point {{ i32 x; }} enum color {{ red, green }} func number(i32 a) {{ }} func show(const ref string a) {{ }} func none() {{ }} func mark(color a) {{ }}\nfunc f(bool b, i32 i, i64 l, u32 u, f64 d, string s, point p, color c, ptr u8 t, i32[2] g, i64[] h, ref point r) {{\n{} }}", statements), errors);
}

static std::string get_conversion_error(const std::string_view position, const std::string_view from, const std::string_view to) {
    return std::format("{} A value of the type `{}` cannot be converted to `{}` automatically.\n", position, from, to);
}

TEST(value_type_check, no_automatic_conversion) {
    expect_statement_errors("i32 a = l;", get_conversion_error("3:9", "i64", "i32"));
    expect_statement_errors("u32 a = i;", get_conversion_error("3:9", "i32", "u32"));
    expect_statement_errors("i32 a <- l;", get_conversion_error("3:10", "i64", "i32"));
    expect_statement_errors("i = s;", get_conversion_error("3:5", "string", "i32"));
    expect_statement_errors("i32 a = p;", get_conversion_error("3:9", "point", "i32"));
    expect_statement_errors("bool a = p;", get_conversion_error("3:10", "point", "bool"));
    expect_statement_errors("bool a = g;", get_conversion_error("3:10", "i32[2]", "bool"));
    expect_statement_errors("r = i;", get_conversion_error("3:5", "i32", "point"));
    expect_statement_errors("point a = { x = l };", get_conversion_error("3:17", "i64", "i32"));
    expect_statement_errors("i32[] a := g; a = h;", get_conversion_error("3:19", "i64[]", "i32[]"));
    expect_statement_errors("i32[3] a = g;", get_conversion_error("3:12", "i32[2]", "i32[3]"));
    expect_statement_errors("owned i32[] a := { \"x\" };", get_conversion_error("3:21", "string", "i32"));
}

TEST(value_type_check, enums) {
    expect_statement_errors("i32 a = c;", get_conversion_error("3:9", "color", "i32"));
    expect_statement_errors("color a = 1;", get_conversion_error("3:11", "i64", "color"));
    expect_statement_errors("mark(1);", get_conversion_error("3:6", "i64", "color"));
    expect_statement_errors("color a = color::red; mark(color(1)); i32 e = i32(c);", "");
}

TEST(value_type_check, literals) {
    expect_statement_errors("u8 a = 300;", "3:8 This number does not fit in the type `u8`.\n");
    expect_statement_errors("u8 a = -1;", "3:8 The result of this calculation does not fit in the type `u8`.\n");
    expect_statement_errors("u8 a = b ? 1 : 300;", "3:16 This number does not fit in the type `u8`.\n");
    expect_statement_errors("i32 a = 1.5;", "3:9 A floating-point literal is not rounded automatically. Write an integer, or `i32(...)`.\n");
    expect_statement_errors("i32 a = 2.0;", "3:9 A floating-point literal is not rounded automatically. Write an integer, or `i32(...)`.\n");
    expect_statement_errors("u8 a = 10; f32 e = 1.5; f64 x = 1; u64 y = 0xFFFFFFFFFFFFFFFF; i32 z = i32(1.5); u8 v = b ? 1 : 2; u8 w = 'b'; string q = 'b';", "");
}

//see /docs/language/types/conversions.md#types-of-literals
TEST(value_type_check, floating_point_literals_that_are_too_large) {
    //no type contains these
    for (const std::string_view statement : {"var a = 1e400;", "f64 a = 1e400;", "f32 a = 1e400;", "bool a = 1e400;", "i32 a = i32(1e400);", "f64 a = f64(1e400);", "string a = \"\" + 1e400;", "if (1e400) { }", "f64 a = d * 1e400;"}) {
        const auto column = std::to_string(statement.find("1e400") + 1);
        expect_statement_errors(statement, "3:" + column + " This number does not fit in the type `f64`.\n");
    }

    for (const std::string_view statement : {"f32 a = 1e39;", "f32 a = -1e39;", "f32 a = 1 + 1e39;", "f32 a = b ? 1 : 1e39;", "f32 a = 1; a = 1e39;", "f32 a = 1; a += 1e39;", "f32 a = 1; f64 e = a * 1e39;", "f32[2] a = { 1, 1e39 };"}) {
        const auto column = std::to_string(statement.find("1e39") + 1);
        expect_statement_errors(statement, "3:" + column + " This number does not fit in the type `f32`.\n");
    }

    expect_statement_errors("f32 a = 3.4028235e38; f64 e = 1.7976931348623157e308; f32 x = 1e-60; f64 y = 1e-400; f32 z = f32(1e300); f32 w = 1e38 * 10; f64 v = 99999999999999999999; i32 q = i32(1e300);", "");
    expect_analysis_errors("func f(f32 a) { }\nf(1e39);", "2:3 This number does not fit in the type `f32`.\n");
    expect_analysis_errors("func f(f32 a) { } func f(f64 a) { } f(1e39);", "");
}

TEST(value_type_check, valid_conversions) {
    expect_statement_errors("i64 a = i; f64 e = i; f32 x = d; i32 y = d; string z = i; string v = b; bool w = i; i32 q = b; bool k = s; bool m = h; bool n = r; i32 o = i * d;", "");
    expect_statement_errors("show(i); show(\"x\"); number(d); number(b); ref i32 a := i; i64 e = a; a = u8(1); point x = r; point y = c == color::red ? p : r;", "");
    expect_statement_errors("bool a = t; string e = string(t); bool x = ptr(l); ptr ptr u8 y := t; bool z = y;", "");
}

TEST(value_type_check, text_of_c) {
    expect_statement_errors("show(t);", "3:6 A `ptr u8` is not converted to a `string` automatically. Use `string(...)` to copy a text of C, or an index for a single byte.\n");
    expect_analysis_errors("func f(ptr u8 t) -> string { return t; }", "1:37 A `ptr u8` is not converted to a `string` automatically. Use `string(...)` to copy a text of C, or an index for a single byte.\n");
}

TEST(value_type_check, value_without_a_type) {
    expect_statement_errors("number(none());", "3:8 This function does not return a value, so its result cannot be used.\n");
    expect_statement_errors("number(ptr(l));", "3:8 The type of the value at this address is not known. Assign the address to a `ptr` first.\n");
}

TEST(value_type_check, arguments) {
    expect_statement_errors("number(l);", get_conversion_error("3:8", "i64", "i32"));
    expect_statement_errors("number(<- l);", get_conversion_error("3:11", "i64", "i32"));
    expect_statement_errors("show(p);", get_conversion_error("3:6", "point", "string"));
    expect_analysis_errors("struct s { constructor(i32 a) { } func m(i32 a) { } } func f(string t, s x, ref func(i32) g) {\ns(t); x.m(t); g(t); }", get_conversion_error("2:3", "string", "i32") + get_conversion_error("2:11", "string", "i32") + get_conversion_error("2:17", "string", "i32"));
}

TEST(value_type_check, returned_value_and_exit_code) {
    expect_analysis_errors("func f(i64 a) -> i32 { return a; }", get_conversion_error("1:31", "i64", "i32"));
    expect_analysis_errors("func f(i32 a) -> i64 { return a; } func g() -> u8 { return 5; }", "");
    expect_statement_errors("exit l;", get_conversion_error("3:6", "i64", "i32"));
    expect_statement_errors("exit s;", get_conversion_error("3:6", "string", "i32"));
    expect_statement_errors("if (b) { exit 1; } if (i) { exit d; } if (i == 1) { exit; } exit u8(1);", "");
}

TEST(value_type_check, variable_of_a_foreach) {
    expect_statement_errors("foreach (point x in g) { }", get_conversion_error("3:21", "i32", "point"));
    expect_statement_errors("foreach (i32 x in h) { }", get_conversion_error("3:19", "i64", "i32"));
    expect_statement_errors("foreach (string x in g) { } foreach (i64 x in g) { } foreach (i32 x in { 1, 2 }) { } foreach (const ref i64 x in g) { }", "");
}

TEST(value_type_check, default_values) {
    expect_analysis_errors("struct s { i32 a = \"x\"; u8 b = 300; i32 c = 1; }", get_conversion_error("1:21", "string", "i32") + "1:32 This number does not fit in the type `u8`.\n");
    expect_analysis_errors("func f(i32 a = \"x\") { }", get_conversion_error("1:17", "string", "i32"));
    expect_analysis_errors("struct s<T> { T a = 1; } struct p { i32 x; }\nfunc f(s<i32> a, s<string> b) { } func g(s<p> c) { }", "2:42 `s<p>` cannot be used: A value of the type `i64` cannot be converted to `p` automatically (1:21).\n");
    expect_analysis_errors("struct s<T> { T a; i32 b = \"x\"; }\nfunc f(s<i32> a, s<string> b) { }", get_conversion_error("1:29", "string", "i32"));
}

TEST(value_type_check, module_level_statements) {
    expect_analysis_errors("module a { i32 x = \"x\"; }\nmodule b { i32 y = 1; }\nstring s = 1; i32 z = s;", get_conversion_error("1:21", "string", "i32") + get_conversion_error("3:23", "string", "i32"));
}

TEST(value_type_check, generic_code) {
    expect_analysis_errors("func f<T>(T a) { i32 x = \"x\"; }\nfunc g() { f(1); f(\"\"); }", get_conversion_error("1:27", "string", "i32"));
    expect_analysis_errors("func f<T>(T a) { i32 x = a; }\nfunc g(i32 a, string b) { f(a); f(b); f(b); }", "2:33 `f<string>` cannot be used: A value of the type `string` cannot be converted to `i32` automatically (1:26).\n");
    expect_analysis_errors("struct pair<A, B> { A a; B b; constructor(A x, B y) { a <- x; b <- y; } func first() -> A { return a; } } func make<T>(T v) -> pair<T, i32> { return pair<T, i32>(v, 1); }\nfunc g() { pair<string, i32> p = make(\"x\"); string s = p.first(); pair<i32, string> q = pair<i32, string>(1, \"y\"); }", "");
}

//see /docs/language/types/simd.md#creating-a-value and /docs/language/types/simd.md#comparisons-and-masks
TEST(value_type_check, simd_values) {
    const std::string start = "func g(simd128<f32> v) { } func h(simd128<f32> a, simd128<i32> b, simd128<u32> m, simd256<f32> w, i32 n, f64 d) {\n";
    const auto get_number_error = [](const std::string &position, const std::string &type) { return position + " A number is only converted to a `" + type + "` automatically if it is an operand. Write `" + type + "(...)`.\n"; };
    const std::string mask_error = " A `simd128<u32>` is not a `bool`. Use `simd_any(...)` or `simd_all(...)` for a mask.\n";

    expect_analysis_errors(start + "simd128<i32> v = 5; }", get_number_error("2:18", "simd128<i32>"));
    expect_analysis_errors(start + "a = n; }", get_number_error("2:5", "simd128<f32>"));
    expect_analysis_errors(start + "g(1); }", get_number_error("2:3", "simd128<f32>"));
    expect_analysis_errors(start + "a = b; }", get_conversion_error("2:5", "simd128<i32>", "simd128<f32>"));
    expect_analysis_errors(start + "a = w; }", get_conversion_error("2:5", "simd256<f32>", "simd128<f32>"));
    expect_analysis_errors(start + "n = b; }", get_conversion_error("2:5", "simd128<i32>", "i32"));
    expect_analysis_errors(start + "bool x = m; }", "2:10" + mask_error);
    expect_analysis_errors(start + "b = { n, 1, 2, m }; }", get_conversion_error("2:16", "simd128<u32>", "i32"));
    expect_analysis_errors(start + "a = { n, 1, 2, 3 }; simd128<f32> v = a; g({ 1, 2, 3, 4 }); g(simd128<f32>(n)); var x = a < 2; x = m; simd128<f32>[2] l = { a, { 1, 2, 3, 4 } }; l[n] = a * d; b = { n, 1, 2, d }; }", "");
    expect_analysis_errors("func f(simd128<f32> a = { 1, 2, 3, 4 }, simd128<f32> b = simd128<f32>(2), simd256<i8> c = simd256<i8>()) { } struct s { simd128<i32> v = { 1, 2, 3, 4 }; } func g() { f(); s v; }", "");
}

TEST(value_type_check, damaged_simd_source) {
    expect_no_crash_if_damaged("func f<T>(simd128<T> a, T[] b, u64 i) -> T { a = { 1, 2, 3, 4 }; simd_store(b, i, simd_load<simd128<T>>(b, 1) * 2); a[1] = simd_sum(simd_shuffle(a, { 3, 2, 1, 0 })); return simd_select(a < 1, a, -a)[0]; } func g(simd128<f32> a, f32[] b) { f(a, b, 1); }");
}

TEST(value_type_check, damaged_source) {
    expect_no_crash_if_damaged("struct s { i32 x = 1; } func use(i64 a) -> i32 { return 1; } func f(i32 i, i32[] h) -> string { i64 a = i; use(i); s p = { x = 2 }; foreach (i64 x in h) { } if (i) { exit 1; } return i; }");
}
