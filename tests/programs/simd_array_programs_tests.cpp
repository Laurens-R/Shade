//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "run_source.hpp"

namespace {
    /// Gives each element of an array another value.
    constexpr std::string_view arrays = R"(
func fill(simd128<i32>[] items, i32 first) { for (i32 i = 0; i < i32(lengthof(items)); i++) { items[i] = { first + i, first + i * 2, first - i, i }; } }
func fill(simd256<f32>[] items, f32 first) { for (i32 i = 0; i < i32(lengthof(items)); i++) { for (i32 j = 0; j < 8; j++) { items[i][j] = first + i * 8 + j; } } }
)";

    /// Compares a calculation with arrays with a loop that does the same for each element, for arrays with 0, 1 and many elements.
    void expect_same_as_loop(const std::string_view type, const std::string_view calculation, const std::string_view single_calculation) {
        SCOPED_TRACE(calculation);

        for (const int count : {0, 1, 2, 7, 100}) {
            SCOPED_TRACE(count);
            expect_exit_code(std::format(R"({0}
func main() {{
    i32 count = {2};
    owned {1}[] a := {1}[count]; owned {1}[] b := {1}[count]; owned {1}[] c := {1}[count];
    fill(a, 3); fill(b, 5); fill(c, 7);
    {1} v = {1}(2);
    owned {1}[] expected := {1}[count];
    for (i32 i = 0; i < count; i++) {{ expected[i] = {4}; }}
    {3}
    for (i32 i = 0; i < count; i++) {{ if (simd_any(a[i] != expected[i])) {{ exit 1; }} }}
    exit 2;
}})", arrays, type, count, calculation, single_calculation), 2);
        }
    }

    void expect_integers(const std::string_view calculation, const std::string_view single_calculation) {
        expect_same_as_loop("simd128<i32>", calculation, single_calculation);
    }

    void expect_floating_point(const std::string_view calculation, const std::string_view single_calculation) {
        expect_same_as_loop("simd256<f32>", calculation, single_calculation);
    }
}

TEST(simd_array_programs, operators) {
    expect_integers("a = b + c;", "b[i] + c[i]");
    expect_integers("a = b * 3 - c;", "b[i] * 3 - c[i]");
    expect_integers("a = -b + ~c;", "-b[i] + ~c[i]");
    expect_integers("a = (b & c) | (b ^ v);", "(b[i] & c[i]) | (b[i] ^ v)");
    expect_integers("a = (b << 2) + (c >> count);", "(b[i] << 2) + (c[i] >> count)");
    expect_floating_point("a = b * 1.5 + c / v;", "b[i] * 1.5 + c[i] / v");
    expect_floating_point("a = -b - c;", "-b[i] - c[i]");
}

TEST(simd_array_programs, compound_operators) {
    expect_integers("a += b;", "a[i] + b[i]");
    expect_integers("a *= 3;", "a[i] * 3");
    expect_integers("a -= b * c;", "a[i] - b[i] * c[i]");
    expect_integers("a <<= 2;", "a[i] << 2");
    expect_integers("a ^= v;", "a[i] ^ v");
    expect_floating_point("a /= b + 1;", "a[i] / (b[i] + 1)");
}

TEST(simd_array_programs, functions_and_conversions) {
    expect_integers("a = simd_select(b < c, b, c);", "simd_select(b[i] < c[i], b[i], c[i])");
    expect_integers("a = simd_select(b == v, 7, c);", "simd_select(b[i] == v, 7, c[i])");
    expect_integers("a = simd_min(b, c) + simd_max(b, 6) + simd_abs(c);", "simd_min(b[i], c[i]) + simd_max(b[i], 6) + simd_abs(c[i])");
    expect_integers("a = simd_shuffle(b, c, { 0, 5, 2, 7 }) + simd_shuffle(b, { 3, 2, 1, 0 });", "simd_shuffle(b[i], c[i], { 0, 5, 2, 7 }) + simd_shuffle(b[i], { 3, 2, 1, 0 })");
    expect_integers("a = simd_cast<simd128<i32>>(simd_cast<simd128<u8>>(b) + 1);", "simd_cast<simd128<i32>>(simd_cast<simd128<u8>>(b[i]) + 1)");
    expect_integers("a = simd128<i32>(simd128<f32>(b) * 2.0);", "simd128<i32>(simd128<f32>(b[i]) * 2.0)");
    expect_floating_point("a = simd_sqrt(b) + simd_floor(c * 0.3) + simd_ceil(c * 0.3) + simd_trunc(c * 0.3) + simd_round(c * 0.3);", "simd_sqrt(b[i]) + simd_floor(c[i] * 0.3) + simd_ceil(c[i] * 0.3) + simd_trunc(c[i] * 0.3) + simd_round(c[i] * 0.3)");
}

TEST(simd_array_programs, target_that_is_also_an_operand) {
    expect_integers("a = a * b;", "a[i] * b[i]");
    expect_integers("a = b + a * a;", "b[i] + a[i] * a[i]");
    //the first element is read before any element changes
    expect_integers("if (count > 0) { simd128<i32> first = a[0]; for (i32 i = 0; i < count; i++) { expected[i] = expected[i] * first; } a = a * a[0]; }", "a[i]");
}

TEST(simd_array_programs, fixed_arrays) {
    expect_exit_code("simd128<i32>[3] a = { simd128<i32>(1), simd128<i32>(2), simd128<i32>(3) }; simd128<i32>[3] b = a * 2; b += a; exit simd_sum(b[0] + b[1] + b[2]);", 72);
    //with a dynamic one
    expect_exit_code("i32 n = 2; owned simd128<i32>[] a := simd128<i32>[n]; a[0] = simd128<i32>(1); a[1] = simd128<i32>(2); simd128<i32>[2] b = a + 1; a = b * b; exit simd_sum(a[0] + a[1]);", 52);
    //a field, also in a list and in a constructor
    expect_exit_code("struct line { simd128<i32>[2] items; constructor(simd128<i32>[] other) { this.items = other * 2; } func grow() { items *= items; } } func main() { simd128<i32>[2] a = { simd128<i32>(1), simd128<i32>(2) }; line l = line(a); l.grow(); exit simd_sum(l.items[0] + l.items[1]); }", 80);
    expect_exit_code("struct line { simd128<i32>[2] items; } func main() { simd128<i32>[2] a = { simd128<i32>(1), simd128<i32>(2) }; line l = { items = a + 1 }; l = { items = l.items * l.items }; exit simd_sum(l.items[0] + l.items[1]); }", 52);
    //an array in an array
    expect_exit_code("simd128<i32>[2][2] rows; rows[0] = rows[1] + 1; rows[1] = rows[0] * 3; exit simd_sum(rows[0][1] + rows[1][0]);", 16);
}

TEST(simd_array_programs, operands_are_evaluated_once_and_in_order) {
    expect_exit_code(R"(
i32 calls = 0;
func count(i32 expected) -> i32 { if (calls != expected) { exit 100 + expected; } calls++; return expected; }
func get(simd128<i32>[] items, i32 expected) -> simd128<i32>[] { count(expected); return items; }
func main() {
    i32 n = 5; owned simd128<i32>[] a := simd128<i32>[n]; owned simd128<i32>[] b := simd128<i32>[n];
    b = b + 2;
    get(a, 0) = get(b, 1) * count(2) + get(b, 3) * count(4);
    get(a, 5) += count(6);
    exit simd_sum(a[4]);
})", 72);
    //a call gives the variable another array between its uses
    expect_exit_code(R"(
simd128<i32>[2] first = { simd128<i32>(1), simd128<i32>(1) };
simd128<i32>[2] second = { simd128<i32>(10), simd128<i32>(10) };
simd128<i32>[] current := first;
func change() -> i32 { current := second; return 2; }
func main() { simd128<i32>[2] result = current * change() + current; exit simd_sum(result[1]); })", 48);
}

TEST(simd_array_programs, temporary_arrays) {
    expect_exit_code("func make(i32 n) -> owned simd128<i32>[] { owned simd128<i32>[] items := simd128<i32>[n]; items += n; return items; } func main() { i32 n = 3; simd128<i32>[3] a = make(n) * make(n); exit simd_sum(a[2]); }", 36);
    expect_exit_code("func make() -> simd128<i32>[2] { return { simd128<i32>(3), simd128<i32>(4) }; } func main() { simd128<i32>[2] a = make() * make(); exit simd_sum(a[0] + a[1]); }", 100);
    expect_exit_code("func choose(bool first) -> i32 { simd128<i32>[2] a = { simd128<i32>(1), simd128<i32>(2) }; simd128<i32>[2] b = { simd128<i32>(3), simd128<i32>(4) }; simd128<i32>[2] c = (first ? a : b) * 2; return simd_sum(c[0]); } func main() { exit choose(true) * 10 + choose(false); }", 104);
}

TEST(simd_array_programs, different_numbers_of_elements) {
    constexpr std::string_view message = "The arrays do not have the same number of elements.";
    const auto expect_error = [&](const std::string_view statement) {
        SCOPED_TRACE(statement);
        const auto source = std::format("func main() {{ i32 n = 3; owned simd128<i32>[] a := simd128<i32>[n]; owned simd128<i32>[] b := simd128<i32>[n + 1]; simd128<i32>[4] c; simd128<i32>[] none := null;\n{} exit 0; }}", statement);
        EXPECT_EQ(describe_run(source, true).contains(message), true) << describe_run(source, true);
        EXPECT_EQ(describe_run(source, false).contains(message), true) << describe_run(source, false);
    };

    expect_error("a = b * 2;");
    expect_error("a = a * b;");
    expect_error("a += b;");
    expect_error("c = a + 1;");
    expect_error("a = c + 1;");
    expect_error("simd128<i32>[4] d = a + 1;");

    expect_exit_code("func main() { i32 n = 4; owned simd128<i32>[] b := simd128<i32>[n]; simd128<i32>[4] c = b + 1; b = c * c; exit simd_sum(b[3]); }", 4);
}

TEST(simd_array_programs, array_that_is_null) {
    for (const std::string_view statement : {"a = none * 2;", "none = a * 2;", "none += 1;", "a = a + none;"}) {
        SCOPED_TRACE(statement);
        const auto source = std::format("func main() {{ simd128<i32>[2] a; simd128<i32>[] none := null;\n{} exit 0; }}", statement);
        EXPECT_TRUE(describe_run(source, true).contains("A value that is null is used.")) << describe_run(source, true);
        EXPECT_TRUE(describe_run(source, false).contains("A value that is null is used.")) << describe_run(source, false);
    }
}

TEST(simd_array_programs, other_places_of_the_language) {
    //module-level statements
    expect_exit_code("simd128<i32>[2] a = { simd128<i32>(1), simd128<i32>(2) }; simd128<i32>[2] b = a * 2 + 1; b -= a; exit simd_sum(b[0] + b[1]);", 20);
    //an array that a lambda has captured
    expect_exit_code("func main() { simd128<i32>[2] a = { simd128<i32>(1), simd128<i32>(2) }; ref func(i32) f := [ref a](i32 x) { a = a * x; a += 1; }; f(3); exit simd_sum(a[0] + a[1]); }", 44);
    //a macro, a loop that is left, and a calculation in each pass
    expect_exit_code("@macro func grow(simd128<i32>[] items, i32 x) { items += x; } func main() { simd128<i32>[2] a; for (i32 i = 0; i < 10; i++) { if (i == 4) { break; } grow(a, i); a = a * 1; } exit simd_sum(a[1]); }", 24);
    //an operand that contains a calculation itself
    expect_exit_code("func twice(simd128<i32>[] items) -> i32 { simd128<i32>[2] copy = items * 2; return simd_sum(copy[0]); } func main() { simd128<i32>[2] a = { simd128<i32>(1), simd128<i32>(2) }; a = a * twice(a) + a; exit simd_sum(a[0] + a[1]); }", 108);
}

TEST(simd_array_programs, generic_code) {
    expect_exit_code(R"(
func scale<T>(simd128<T>[] items, T factor) { items = items * factor + simd128<T>(1); }
func combine<T>(T[] target, const T[] a, const T[] b) { target = a * b; target += a; }
func main() {
    simd128<i32>[2] a = { simd128<i32>(1), simd128<i32>(2) };
    scale(a, 3);
    simd128<i32>[2] b;
    combine<simd128<i32>>(b, a, a);
    exit simd_sum(b[0] + b[1]);
})", 304);
}
