//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "emitted_source.hpp"

namespace {
    constexpr std::string_view declarations = "@alias(simd128<f32>) struct vec4 { f32 x; f32 y; f32 z; f32 w; } @alias(u32[4]) struct version { u32 major; u32 minor; u32 patch; u32 build; }\n";

    /// Both functions must have exactly the same code, including the signature, the slots and the rows of SIMD data. The position of the code is the same too.
    void expect_same_code(const std::string_view function, const std::string_view function_of_original_type) {
        SCOPED_TRACE(function);
        const emitted_source source(std::string(declarations) + std::string(function));
        const emitted_source original_source(std::string(declarations) + std::string(function_of_original_type));
        const auto code = source.describe("test");
        EXPECT_NE(code, "<no function>");
        EXPECT_EQ(code, original_source.describe("test"));
        EXPECT_EQ(source.program.simd_rows.rows, original_source.program.simd_rows.rows);
    }
}

//see /docs/compiler/parser/aliases.md
TEST(alias_emitter, value_of_a_simd_type) {
    expect_same_code("func test(vec4 a, vec4 b) -> vec4 { return a * b + 1; }", "func test(simd128<f32> a, simd128<f32> b) -> simd128<f32> { return a * b + 1; }");
    expect_same_code("func test(vec4 a) -> f32 { a.y = a.w; return a.x; }", "func test(simd128<f32> a) -> f32 { a[1] = a[3]; return a[0]; }");
    expect_same_code("func test(ref vec4 a) { a.y += 2; }", "func test(ref simd128<f32> a) { a[1] += 2; }");
    expect_same_code("func test(f32 n) -> vec4 { return { 1, n, 3, 4 }; }", "func test(f32 n) -> simd128<f32> { return { 1, n, 3, 4 }; }");
    expect_same_code("func test(f32 n) -> vec4 { return { x = 1, y = n, z = 3, w = 4 }; }", "func test(f32 n) -> simd128<f32> { return { 1, n, 3, 4 }; }");
    expect_same_code("func test() -> vec4 { vec4 v; return v; }", "func test() -> simd128<f32> { simd128<f32> v; return v; }");
    expect_same_code("func test(vec4 a, vec4 b) -> f32 { return simd_sum(simd_max(a, b)); }", "func test(simd128<f32> a, simd128<f32> b) -> f32 { return simd_sum(simd_max(a, b)); }");
}

TEST(alias_emitter, value_of_an_array) {
    expect_same_code("func test(i32 i) -> u32 { version v = { 1, 2, 3, 4 }; version w = v; v[i] = 5; return v[i] + w[i]; }", "func test(i32 i) -> u32 { u32[4] v = { 1, 2, 3, 4 }; u32[4] w = v; v[i] = 5; return v[i] + w[i]; }");
    expect_same_code("func test(ref version v) -> u32 { v.patch = 5; return v.minor; }", "func test(ref version v) -> u32 { v[2] = 5; return v[1]; }");
    expect_same_code("func test() -> version { return { major = 1, minor = 2, patch = 3, build = 4 }; }", "func test() -> version { return { 1, 2, 3, 4 }; }");
}

TEST(alias_emitter, arrays) {
    expect_same_code("func test(vec4[] a, const simd128<f32>[] b, vec4 v) { a = a * b + v; }", "func test(simd128<f32>[] a, const simd128<f32>[] b, simd128<f32> v) { a = a * b + v; }");
    expect_same_code("func test(vec4[] a, i32 i) -> f32 { a[i].y = 2; return a[0].x; }", "func test(simd128<f32>[] a, i32 i) -> f32 { a[i][1] = 2; return a[0][0]; }");
    expect_same_code("func test(vec4[] a) -> simd128<f32>[] { return a; }", "func test(simd128<f32>[] a) -> simd128<f32>[] { return a; }");
    expect_same_code("func test(version[] a) -> u32[][4] { return a; }", "func test(u32[][4] a) -> u32[][4] { return a; }");
    expect_same_code("func test() -> f32 { vec4[2] a; simd128<f32>[2] b = a; return b[1][0]; }", "func test() -> f32 { simd128<f32>[2] a; simd128<f32>[2] b = a; return b[1][0]; }");
}

TEST(alias_emitter, generic_alias) {
    constexpr std::string_view vector = "@alias(simd128<T>) struct vector<T> { T x; T y; T z; T w; } ";
    expect_same_code(std::string(vector) + "func test(vector<f32> a, simd128<f32> b) -> f32 { a = a * b + 1; a.y = 2; return a.w; }", std::string(vector) + "func test(simd128<f32> a, simd128<f32> b) -> f32 { a = a * b + 1; a[1] = 2; return a[3]; }");
    expect_same_code(std::string(vector) + "func test(vector<i32>[] a) { a = a * 2; a[0].x = 1; }", std::string(vector) + "func test(simd128<i32>[] a) { a = a * 2; a[0][0] = 1; }");
}

//a conversion gives no instruction
TEST(alias_emitter, conversions) {
    expect_same_code("func test(vec4 a) -> simd128<f32> { return a; }", "func test(simd128<f32> a) -> simd128<f32> { return a; }");
    expect_same_code("func test(simd128<f32> a) -> vec4 { return vec4(a); }", "func test(simd128<f32> a) -> simd128<f32> { return a; }");
    expect_same_code("func test(ref vec4 a) -> ref simd128<f32> { return a; }", "func test(ref simd128<f32> a) -> ref simd128<f32> { return a; }");
}
