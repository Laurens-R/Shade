//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <format>
#include <string_view>

#include <gtest/gtest.h>

#include "analyzed_source.hpp"

/// The statements are on the second line.
static void expect_statement_errors(const std::string_view statements, const std::string_view errors) {
    expect_analysis_errors(std::format("struct line {{ simd128<f32>[4] items; simd128<f32>[] others; }} func total(const simd128<f32>[] items) {{ }} func f(simd128<f32>[] a, simd128<f32>[] b, simd128<f32>[4] four, simd128<f32>[8] eight, simd128<f32> v, bool c, line l) {{\n{} }}", statements), errors);
}

static void expect_wrong_place(const std::string_view statements, const std::string_view column) {
    expect_statement_errors(statements, std::format("2:{} The result of a calculation with arrays needs an array that exists. It can only be the complete value of `=` or a compound operator.\n", column));
}

TEST(array_calculation_check, complete_value_of_an_assignment) {
    expect_statement_errors("a = a * b + v; a *= 2; a += a * b; a = simd_sqrt(-a); four = a * b;", "");
    expect_statement_errors("simd128<f32>[4] d = a * b; d = four + d;", "");
    expect_statement_errors("l.items = l.others * 2; l.others = l.items * l.items; l = { items = a * b, others := a };", "");
    expect_statement_errors("a = (c ? a : b) * 2; a = a * (c ? v : a[0]);", "");
}

TEST(array_calculation_check, every_other_place) {
    expect_wrong_place("total(a * b);", "9");
    expect_wrong_place("var x = a * b;", "11");
    expect_wrong_place("a = c ? a * b : b;", "11");
    expect_wrong_place("a = c ? b : a * b;", "15");
    expect_wrong_place("u64 x = lengthof(a * b);", "20");
    expect_wrong_place("v = (a * b)[0];", "8");
    expect_wrong_place("foreach (simd128<f32> x in a * b) { }", "30");
    expect_wrong_place("v = (a * b)[0] * 2;", "8");
    expect_wrong_place("simd128<f32>[2][4] x = { a * b, four };", "28");
    expect_wrong_place("l = { items = four, others := a * b };", "33");
}

TEST(array_calculation_check, returned_value) {
    constexpr std::string_view message = "The result of a calculation with arrays needs an array that exists. It can only be the complete value of `=` or a compound operator.";
    expect_analysis_errors("func f(simd128<f32>[] a) -> simd128<f32>[] { return a * 2; }", std::format("1:55 {}\n", message));
    expect_analysis_errors("func f(simd128<f32>[] a) -> owned simd128<f32>[] { return a * 2; }", std::format("1:61 {}\n", message));
    expect_analysis_errors("func f(simd128<f32>[] a) -> simd128<f32>[4] { return a * 2; }", std::format("1:56 {}\n", message));
}

TEST(array_calculation_check, type_and_size_of_the_target) {
    expect_statement_errors("v = a * b;", "2:7 A value of the type `simd128<f32>[]` cannot be converted to `simd128<f32>` automatically.\n");
    expect_statement_errors("v += a;", "2:3 A value of the type `simd128<f32>[]` cannot be converted to `simd128<f32>` automatically.\n");
    expect_statement_errors("a = a < b;", "2:7 A value of the type `simd128<u32>[]` cannot be converted to `simd128<f32>[]` automatically.\n");
    expect_statement_errors("four = eight * 2;", "2:14 The arrays in a calculation must have the same number of elements, and 8 is not 4.\n");
    expect_statement_errors("simd128<f32>[4] x = eight * 2;", "2:27 The arrays in a calculation must have the same number of elements, and 8 is not 4.\n");
}

TEST(array_calculation_check, constant_target) {
    expect_analysis_errors("func f(const simd128<f32>[] a) { a = a * 2; }", "1:36 This is `const`, or a part of something that is, so it cannot be changed.\n");
    expect_analysis_errors("func f(const simd128<f32>[] a) { a *= 2; }", "1:36 This is `const`, or a part of something that is, so it cannot be changed.\n");
}

TEST(array_calculation_check, damaged_source) {
    expect_no_crash_if_damaged("func f(simd128<f32>[] a, simd128<f32>[4] b) { a = simd_select(a < b, -a * 2, b); a += simd_shuffle(a, { 3, 2, 1, 0 }); b = simd128<f32>(simd_cast<simd128<i32>>(a)); }");
}
