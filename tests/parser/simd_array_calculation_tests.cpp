//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/type_checker.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

namespace {
    constexpr std::string_view parameters = "(simd128<f32>[] a, const simd128<f32>[] b, simd128<f32>[4] four, simd128<f32>[8] eight, simd128<i32>[] i, simd128<u32>[] m, simd128<i64>[] l, simd128<f32> v, simd128<i32> w, i32 n, f64 d, i32[] numbers, ref simd128<f32>[] addresses, simd128<f32>[][] rows)";

    /// The statements of `f`, or all errors. The body is on line 2.
    std::string describe(const std::string_view body) {
        parsed_source source(shade::cstring(("func f" + std::string(parameters) + " {\n" + std::string(body) + " }").c_str()));
        return source.context.get_errors().empty() ? describe_function(source.get_function("f")) : source.describe_errors();
    }

    void expect_statements(const std::vector<std::pair<std::string_view, std::string_view>> &statements) {
        for (const auto &[body, expected] : statements) {
            SCOPED_TRACE(body);
            EXPECT_EQ(describe(body), expected);
        }
    }

    /// Each statement must give exactly one error, with this position in line 2 and this message.
    void expect_messages(const std::vector<std::tuple<std::string_view, std::string_view, std::string_view>> &statements) {
        for (const auto &[body, column, message] : statements) {
            SCOPED_TRACE(body);
            EXPECT_EQ(describe(body), "2:" + std::string(column) + " " + std::string(message) + "\n");
        }
    }

    /// The value of `target = value;` must be a calculation with arrays of this type.
    void expect_type(const std::string_view target, const std::string_view value, const std::string_view type) {
        SCOPED_TRACE(value);
        parsed_source source(shade::cstring(("func f" + std::string(parameters) + " { " + std::string(target) + " = " + std::string(value) + "; }").c_str()));
        ASSERT_EQ(source.describe_errors(), "");
        const auto &calculation = source.get_function("f")->ast->front().get_child_node(1);
        EXPECT_TRUE(shade::type_checker::is_array_calculation(calculation));
        ASSERT_NE(calculation.related_type_expression, nullptr);
        EXPECT_EQ(calculation.related_type_expression->get_name().to_std_string_view(), type);
    }
}

TEST(simd_array_calculation, operators) {
    expect_statements({
        {"a = a * b;", "(= a (* a b))"},
        {"a = a * v + four;", "(= a (+ (* a v) four))"},
        {"a = a * 2 + n;", "(= a (+ (* a simd128<f32>(2)) simd128<f32>(n)))"},
        {"a = d / a;", "(= a (/ simd128<f32>(d) a))"},
        {"a = -a;", "(= a (- a))"},
        {"i = ~i << n;", "(= i (<< (~ i) n))"},
        {"m = a < b;", "(= m (< a b))"},
        {"a *= 2;", "(*= a simd128<f32>(2))"},
        {"a += b * v;", "(+= a (* b v))"},
        {"m &= a == v;", "(&= m (== a v))"},
        {"i >>= 3;", "(>>= i 3)"},
        {"simd128<f32>[4] x = a + 1;", "(define x (= x (+ a simd128<f32>(1))))"},
        {"rows[0] = rows[1] * rows[n];", "(= (at rows 0) (* (at rows 1) (at rows n)))"}
    });
}

TEST(simd_array_calculation, functions_and_conversions) {
    expect_statements({
        {"a = simd_select(a < b, a, 0);", "(= a simd_select[(< a b) a simd128<f32>(0)])"},
        {"a = simd_min(v, simd_sqrt(b));", "(= a simd_min[v simd_sqrt[b]])"},
        {"a = simd128<f32>(i);", "(= a simd128<f32>[](i))"},
        {"i = simd_cast<simd128<i32>>(a);", "(= i simd_cast[a])"}
    });
}

TEST(simd_array_calculation, type_of_the_result) {
    expect_type("a", "a * b", "simd128<f32>[]");
    expect_type("m", "a < 1", "simd128<u32>[]");
    expect_type("a", "four + four", "simd128<f32>[]");
    expect_type("a", "simd128<f32>(i)", "simd128<f32>[]");
    expect_type("i", "simd_cast<simd128<i32>>(b)", "simd128<i32>[]");
    expect_type("a", "simd_shuffle(a, v, { 0, 1, 4, 5 })", "simd128<f32>[]");
}

TEST(simd_array_calculation, rules_for_the_elements) {
    expect_messages({
        {"a = a % b;", "5", "This operator cannot be used with the type `simd128<f32>[]`."},
        {"i = i / i;", "5", "This operator cannot be used with the type `simd128<i32>`."},
        {"a = a + i;", "7", "`simd128<f32>` and `simd128<i32>` cannot be converted to the same type."},
        {"a = simd_sqrt(i);", "15", "`simd_sqrt` cannot be used with the type `simd128<i32>`."},
        {"i = i + 1.5;", "9", "A `f64` would be rounded for the elements of a `simd128<i32>`. Use an integer."},
        {"i = i << i;", "10", "The number of positions of a shift must be one integer, and a `simd128<i32>` is not one."},
        {"l = simd128<i64>(a);", "18", "A value of the type `simd128<f32>` cannot be converted to `simd128<i64>`."},
        {"f32 x = simd_sum(a);", "18", "`simd_sum` needs a SIMD value, and a `simd128<f32>[]` is not one."},
        {"bool x = simd_any(m);", "19", "`simd_any` needs a SIMD value, and a `simd128<u32>[]` is not one."},
        {"addresses[0] = addresses * 2;", "16", "This operator cannot be used with the type `ref simd128<f32>[]`."},
        {"numbers = numbers * 2;", "11", "This operator cannot be used with the type `i32[]`."},
        {"rows = rows * 2;", "8", "This operator cannot be used with the type `simd128<f32>[][]`."}
    });
}

TEST(simd_array_calculation, different_numbers_of_elements) {
    expect_messages({
        {"a = four + eight;", "12", "The arrays in a calculation must have the same number of elements, and 8 is not 4."},
        {"a = four * 2 + (a - eight);", "19", "The arrays in a calculation must have the same number of elements, and 8 is not 4."},
        {"four += eight;", "9", "The arrays in a calculation must have the same number of elements, and 8 is not 4."},
        {"a = simd_max(four, eight);", "20", "The arrays in a calculation must have the same number of elements, and 8 is not 4."}
    });
}

TEST(simd_array_calculation, new_array_as_the_target) {
    constexpr std::string_view message = "The result of a calculation with arrays needs an array that exists. It can only be the complete value of `=` or a compound operator.";
    expect_messages({
        {"owned simd128<f32>[] c := a * b;", "29", message},
        {"simd128<f32>[] c := a * b;", "23", message},
        {"simd128<f32>[] c = a * b;", "22", message},
        {"simd128<f32>[4] c <- a * b;", "24", message},
        {"a := a * b;", "8", message}
    });
}

//whether `T` is a SIMD type is only known in an instance
TEST(simd_array_calculation, templates) {
    parsed_source source("func scale<T>(T[] a, T[] b, T c, simd128<T>[] d) { a = a * b + c; a += b; d = d * d; d = simd128<T>(d); }");
    EXPECT_EQ(source.describe_errors(), "");
}
