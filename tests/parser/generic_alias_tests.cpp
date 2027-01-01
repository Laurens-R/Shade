//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <shared/utils/cstring.hpp>

#include "../analysis/analyzed_source.hpp"

namespace {
    using examples = std::vector<std::pair<std::string_view, std::string_view>>;

    /// All on one line, so that the body of `f` is on line 2.
    constexpr std::string_view declarations =
        "@alias(simd128<T>) struct vector<T> { T x; T y; T z; T w; func sum() -> T { return x + this.y; } } "
        "@alias(simd128<K>) struct color<K> { K r; K g; K b; K a; } "
        "@alias(T[2]) struct pair<T> { T x; T y; } "
        "func first<T>(vector<T> v) -> T { return v.x; } func first_element<T>(simd128<T> v) -> T { return v[0]; } func first_of<T>(T[] v) -> T { return v[0]; } func first_in<T>(vector<T>[] v) -> T { return v[0].x; } "
        "func same<T>(T v) -> T { return v; } func make<T>(T n) -> vector<T> { return { n, n, n, n }; } "
        "func which(vector<f32> v) -> i32 { return 1; } func which(simd128<f32> v) -> i64 { return 2; } "
        "func take(simd128<f32> v) { } func take_all(simd128<f32>[] v) { } func take_part(i32[] v) { } ";

    constexpr std::string_view parameters =
        "(vector<f32> a, vector<i32> b, color<f32> c, simd128<f32> v, pair<i32> n, i32[2] u, ref vector<f32> r, ptr vector<f32> p, vector<f32>[] items, simd128<f32>[] s, i32 i)";

    analyzed_source parse(const std::string_view body) {
        return analyzed_source(shade::cstring((std::string(declarations) + "func test" + std::string(parameters) + " {\n" + std::string(body) + " }").c_str()));
    }

    void expect_statements(const examples &statements) {
        for (const auto &[body, expected] : statements) {
            SCOPED_TRACE(body);
            auto source = parse(body);
            EXPECT_EQ(source.context.get_errors().empty() ? describe_function(source.get_function("test")) : source.describe_errors(), expected);
        }
    }

    void expect_types(const examples &expressions) {
        for (const auto &[expression, expected] : expressions) {
            SCOPED_TRACE(expression);
            auto source = parse("var result = " + std::string(expression) + ";");
            EXPECT_EQ(source.describe_errors(), "");
            EXPECT_EQ(describe_type(source.get_function("test")->variables.back().type_declaration), expected);
        }
    }

    /// Generic code without errors, also if nothing uses it.
    void expect_valid(const std::vector<std::string_view> &functions) {
        for (const auto function : functions) {
            SCOPED_TRACE(function);
            const analyzed_source source(shade::cstring((std::string(declarations) + std::string(function)).c_str()));
            EXPECT_EQ(source.describe_errors(), "");
        }
    }
}

//see /docs/language/types/aliases.md#using-an-alias
TEST(generic_alias, one_value) {
    expect_statements({
        {"a.w = 1;", "(= (at a 3) 1)"},
        {"r.z = 2;", "(= (at r 2) 2)"},
        {"p.y = 2;", "(= (at (at p 0) 1) 2)"},
        {"n.y++;", "((at n 1) ++)"},
        {"vector<f32> q = { 1, 2, 3, 4 };", "(define q (= q vector<f32>{1 2 3 4}))"},
        {"vector<i32> q = { y = 1, x = i, w = 2, z = 3 };", "(define q (= q vector<i32>{(= y 1) (= x i) (= w 2) (= z 3)}))"},
        {"a = v;", "(= a v)"},
        {"u = n;", "(= u n)"},
        {"take(a);", "take[a]"},
        {"take_all(items);", "take_all[items]"},
        {"take_part(n);", "take_part[n]"}
    });
    expect_types({{"a.x", "f32"}, {"b.x", "i32"}, {"a * v", "vector<f32>"}, {"a * 2", "vector<f32>"}, {"a < a", "simd128<u32>"}, {"vector<f32>(c)", "vector<f32>"}, {"vector<f32>(2)", "vector<f32>"}, {"vector<f32>()", "vector<f32>"}, {"simd_cast<vector<i32>>(a)", "vector<i32>"}, {"a.sum()", "f32"}, {"b.sum()", "i32"}, {"simd_sqrt(a)", "vector<f32>"}});

    for (const std::string_view body : {"a = b;", "a = c;", "a * b;", "a + c;", "a.r;", "n + n;", "items = b;", "vector<f64> q;"}) {
        SCOPED_TRACE(body);
        const auto errors = parse(body).describe_errors();
        EXPECT_TRUE(errors.starts_with("2:") && std::ranges::count(errors, '\n') == 1) << errors;
    }
}

TEST(generic_alias, derived_arguments) {
    expect_types({{"first(a)", "f32"}, {"first(b)", "i32"}, {"first<f32>(v)", "f32"}, {"first_element(b)", "i32"}, {"first_of(n)", "i32"}, {"first_of(items)", "vector<f32>"}, {"first_in(items)", "f32"}, {"first_in<f32>(s)", "f32"}, {"same(a)", "vector<f32>"}, {"make(i)", "vector<i32>"}, {"which(a)", "i32"}, {"which(v)", "i64"}});
}

//the original type of a `vector<T>` in generic code is a `simd128<T>` with the same `T`
TEST(generic_alias, generic_code) {
    expect_valid({
        "func f<U>(vector<U> v) -> simd128<U> { return v; }",
        "func f<U>(simd128<U> v) -> vector<U> { return v; }",
        "func f<U>(vector<U> v) -> color<U> { return color<U>(v); }",
        "func f<U>(vector<U>[] v) -> simd128<U>[] { return v; }",
        "func f<U>(pair<U> v) -> U[2] { return v; }",
        "func f<U>(vector<U> v, U n) -> U { vector<U> w = { x = n, y = n, z = n, w = n }; w = w * v + vector<U>(n); w.x += v[1]; return w.x; }",
        "func f<U>(vector<U>[] v, simd128<U> n) { v = v * n; foreach (ref vector<U> item in v) { item.x = n[0]; } }",
        "struct box<U> { vector<U> first; pair<vector<U>> other; }",
        "@alias(simd128<U>) struct a<U> { U x; U y; constructor(U n) { x = n; } func get() -> vector<U> { return vector<U>(this); } func swap() -> a<U> { a<U> b = this; b.x = y; return b; } }"
    });

    for (const std::string_view function : {"func f<U>(vector<U> v) -> color<U> { return v; } func g(vector<f32> v) {\nf(v); }", "func f<U, K>(vector<U> v, color<K> w) {\nv.r = 1; }", "func f<U>(vector<U> v) {\nvector<f32> w = { 1, 2, 3 }; }"}) {
        SCOPED_TRACE(function);
        const analyzed_source source(shade::cstring((std::string(declarations) + std::string(function)).c_str()));
        const auto errors = source.describe_errors();
        EXPECT_TRUE(errors.starts_with("2:") && std::ranges::count(errors, '\n') == 1) << errors;
    }
}

TEST(generic_alias, default_values) {
    expect_valid({
        "func g(vector<f32> a = { 1, 2, 3, 4 }, vector<f32> b = { x = 1, y = 2, z = 3, w = 4 }, vector<f32> c = vector<f32>(2), vector<f32> d = vector<f32>()) { } func f() { g(); }",
        "struct line { vector<f32> from = vector<f32>(1); pair<i32> to = { 1, 2 }; } struct box<T> { vector<T> from = vector<T>(1); }",
        "const i32 limit = 3; func g(bool a = limit > (2)) { }"
    });

    const parsed_source source("@alias(T[1]) struct a<T> { T x; constructor(T n) { x = n; } } func g(a<i32> v = a<i32>(1)) { }");
    EXPECT_EQ(get_only_error_message(source), "Expected a constant expression. Only literals, constants, `sizeof`, enum values, integer conversions and calculations with them can be used.");
}

//an error in the original type of an instance leaves an ordinary struct
TEST(generic_alias, instance_without_an_original_type) {
    const parsed_source source("@alias(T[2]) struct pair<T> { T x; T y; } func f(pair<string> a) -> string { a.x = \"b\"; return a.y; }");
    EXPECT_TRUE(get_only_error_message(source).contains("cannot have an alias"));
}

//see /docs/language/functions.md#exchanging-values-with-c
TEST(generic_alias, exchanged_types) {
    expect_errors("@alias(T[2]) struct pair<T> { T x; T y; } @external_host func f(pair<u32> v) -> pair<u32>; @external_host func g(pair<u32>[] v);", "");
    EXPECT_TRUE(get_only_error_message(parsed_source("@alias(simd128<T>) struct vector<T> { T x; T y; T z; T w; } @external_host func f(vector<f32> v);")).contains("SIMD"));
}

//a program with a mistake never ends the compiler
TEST(generic_alias, damaged_source) {
    expect_no_crash_if_damaged("@alias(simd128<T>) struct vector<T> { T x; T y; T z; T w = 1; constructor(T n) { x = n; } func sum() -> T { return x + this.y; } } @alias(T[2]) struct pair<T> { T x; T y; } "
                               "func g<T>(vector<T> v, pair<T> n = pair<T>()) -> T { return v.x + n.y; } func f(vector<f32> a, simd128<f32>[] s) { a = a * s[0]; vector<f32>[] b := s; b[0].x = g(a); g<f32>(s[1]); }");
}
