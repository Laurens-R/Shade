//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <algorithm>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

namespace {
    using examples = std::vector<std::pair<std::string_view, std::string_view>>;

    constexpr std::string_view parameters = "(simd128<f32> a, simd128<i32> b, simd128<u32> m, simd128<i16> s, simd256<f32> w, f32[] items, const f32[] fixed_items, f32[6] six, ptr f32 p, ref simd128<f32> r, const simd128<f32> c, simd128<f32>[] list, i32 n, f64 d, string text, bool is_set)";

    /// The statements of `f`, or all errors. The body is on line 2.
    std::string describe(const std::string_view body) {
        parsed_source source(shade::cstring(("func g(simd128<f32> v) { } func f" + std::string(parameters) + " {\n" + std::string(body) + " }").c_str()));
        return source.context.get_errors().empty() ? describe_function(source.get_function("f")) : source.describe_errors();
    }

    void expect_statements(const examples &statements) {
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
}

//see /docs/language/types/simd.md#creating-a-value
TEST(simd_expression, creating_a_value) {
    expect_statements({
        {"simd128<f32> v = { 1, 2.0, 3, 4 };", "(define v (= v simd128<f32>{1 2.0 3 4}))"},
        {"simd128<f32> v = { n, d, 3, 4 };", "(define v (= v simd128<f32>{n d 3 4}))"},
        {"a = { 1, 2, 3, 4 };", "(= a simd128<f32>{1 2 3 4})"},
        {"r = { 1, 2, 3, 4 };", "(= r simd128<f32>{1 2 3 4})"},
        {"g({ 1, 2, 3, 4 });", "g[simd128<f32>{1 2 3 4}]"},
        {"simd128<f32>[2] v = { { 1, 2, 3, 4 }, a };", "(define v (= v simd128<f32>[2]{simd128<f32>{1 2 3 4} a}))"},
        {"simd128<f32>(1);", "simd128<f32>(1)"},
        {"simd128<f32>(d);", "simd128<f32>(d)"},
        {"simd128<f32>();", "simd128<f32>()"},
        {"simd128<f32> v;", "(define v)"}
    });
    expect_messages({
        {"simd128<i32> v = { 1, 2, 3 };", "18", "The number of elements in this list is 3, which is not the size of `simd128<i32>`."},
        {"simd128<i32> v = { };", "18", "The number of elements in this list is 0, which is not the size of `simd128<i32>`."},
        {"simd128<f32>(text);", "14", "A value of the type `string` cannot be converted to `simd128<f32>`."}
    });
}

//see /docs/language/functions.md#default-values
TEST(simd_expression, default_values) {
    expect_errors("func g(simd128<f32> a = { 1, 2, 3, 4 }, simd128<f32> b = simd128<f32>(2), simd256<i8> c = simd256<i8>()) { } func f() { g(); }", "");
    EXPECT_TRUE(parsed_source("func h() -> i32 { return 1; } func g(simd128<i32> a = { 1, 2, 3, h() }) { }").has_only_errors_with_position());

    for (const std::string_view parameter : {"simd128<i32> a = simd128<i32>(1) + 2", "simd128<i32> a = -simd128<i32>(1)", "i32 a = simd128<i32>(1)[0]", "simd128<i32>[1] a = { simd128<i32>(1) + 2 }"}) {
        SCOPED_TRACE(parameter);
        const parsed_source source(shade::cstring(("func g(" + std::string(parameter) + ") { }").c_str()));
        EXPECT_EQ(get_only_error_message(source), "Expected a constant expression. Only literals, constants, `sizeof`, enum values, integer conversions and calculations with them can be used.");
    }
}

//see /docs/language/types/simd.md#elements
TEST(simd_expression, elements) {
    expect_statements({
        {"a[0];", "(at a 0)"},
        {"a[n];", "(at a n)"},
        {"r[3] = 1;", "(= (at r 3) 1)"},
        {"a[0] += n;", "(+= (at a 0) f32(n))"},
        {"b[n]++;", "((at b n) ++)"},
        {"list[n][1] = 2;", "(= (at (at list n) 1) 2)"},
        {"lengthof(a);", "(lengthof a)"},
        {"var x = a[1];", "(define x (= x (at a 1)))"}
    });
    expect_messages({
        {"a[4];", "3", "This index is out of bounds."},
        {"a[-1];", "3", "This index is out of bounds."},
        {"c[0] = 1;", "6", "This is `const`, or a part of something that is, so it cannot be changed."},
    });
    EXPECT_TRUE(describe("foreach (f32 x in a) { }").starts_with("2:"));
}

//see /docs/language/types/simd.md#operators
TEST(simd_expression, operators) {
    expect_statements({
        {"a + a;", "(+ a a)"},
        {"a * 2;", "(* a simd128<f32>(2))"},
        {"2.0 / a;", "(/ simd128<f32>(2.0) a)"},
        {"a + n;", "(+ a simd128<f32>(n))"},
        {"b + n;", "(+ b simd128<i32>(n))"},
        {"a - a[0];", "(- a simd128<f32>((at a 0)))"},
        {"r + c;", "(+ r c)"},
        {"a += 2;", "(+= a simd128<f32>(2))"},
        {"a < 2;", "(< a simd128<f32>(2))"},
        {"b << 2;", "(<< b 2)"},
        {"b >>= n;", "(>>= b n)"},
        {"-a;", "(- a)"},
        {"~b;", "(~ b)"},
        {"(a > 2) & (a < 6);", "(& (> a simd128<f32>(2)) (< a simd128<f32>(6)))"},
        {"a = is_set ? a : c;", "(= a (? is_set a c))"}
    });
    expect_messages({
        {"b + 1.5;", "5", "A `f64` would be rounded for the elements of a `simd128<i32>`. Use an integer."},
        {"b + d;", "5", "A `f64` would be rounded for the elements of a `simd128<i32>`. Use an integer."},
        {"b / 2;", "1", "This operator cannot be used with the type `simd128<i32>`."},
        {"a + b;", "3", "`simd128<f32>` and `simd128<i32>` cannot be converted to the same type."},
        {"a + w;", "3", "`simd128<f32>` and `simd256<f32>` cannot be converted to the same type."},
        {"a + text;", "5", "This operator cannot be used with the type `string`."},
        {"a + is_set;", "5", "This operator cannot be used with the type `bool`."},
        {"b << b;", "6", "The number of positions of a shift must be one integer, and a `simd128<i32>` is not one."},
        {"1 << b;", "6", "The number of positions of a shift must be one integer, and a `simd128<i32>` is not one."},
        {"b << d;", "6", "The number of positions of a shift must be one integer, and a `f64` is not one."},
        {"if (a == a) { }", "7", "A `simd128<u32>` is not a `bool`. Use `simd_any(...)` or `simd_all(...)` for a mask."},
        {"while (m) { }", "8", "A `simd128<u32>` is not a `bool`. Use `simd_any(...)` or `simd_all(...)` for a mask."},
        {"m && is_set;", "1", "A `simd128<u32>` is not a `bool`. Use `simd_any(...)` or `simd_all(...)` for a mask."},
        {"!m;", "2", "A `simd128<u32>` is not a `bool`. Use `simd_any(...)` or `simd_all(...)` for a mask."},
    });

    //each of these is exactly one error
    for (const std::string_view body : {"b++;", "--b;", "b % b;", "b %= 2;", "a == null;", "a == text;", "a < is_set;", "a += text;", "b <<= b;", "n += b;", "a && a;", "a ? 1 : 2;", "a + items;", "a.x;", "~a;", "-m;", "foreach (f32 x in a) { }"}) {
        SCOPED_TRACE(body);
        const auto errors = describe(body);
        EXPECT_TRUE(errors.starts_with("2:") && std::ranges::count(errors, '\n') == 1) << errors;
    }
}

TEST(simd_expression, character_literals) {
    expect_statements({
        {"b + 'a';", "(+ b simd128<i32>(97))"},
        {"b == 'a';", "(== b simd128<i32>(97))"}
    });
}

//see /docs/language/types/simd.md#functions
TEST(simd_expression, functions) {
    expect_statements({
        {"simd_min(a, 2);", "simd_min[a simd128<f32>(2)]"},
        {"simd_max(n, b);", "simd_max[simd128<i32>(n) b]"},
        {"simd_sqrt(a + 1);", "simd_sqrt[(+ a simd128<f32>(1))]"},
        {"f32 x = simd_sum(a);", "(define x (= x simd_sum[a]))"},
        {"simd_sum(a) + 1;", "(+ simd_sum[a] 1)"},
        {"simd_select(a < a, a, 0);", "simd_select[(< a a) a simd128<f32>(0)]"},
        {"if (simd_any(a == a)) { }", "(if simd_any[(== a a)] {})"},
        {"simd_cast<simd128<u8>>(a)[3];", "(at simd_cast[a] 3)"},
        {"simd_abs(r);", "simd_abs[r]"},
        {"simd128<f32>(b);", "simd128<f32>(b)"}
    });
    expect_messages({
        {"simd_min(a);", "1", "`simd_min` needs 2 values between the parentheses, and there are 1."},
        {"simd_sum();", "1", "`simd_sum` needs 1 value between the parentheses, and there are 0."},
        {"simd_shuffle(a);", "1", "`simd_shuffle` needs 2 or 3 values between the parentheses, and there are 1."},
        {"simd_sum(n);", "10", "`simd_sum` needs a SIMD value, and a `i32` is not one."},
        {"simd_min(1, 2);", "10", "`simd_min` needs a SIMD value, and a `i64` is not one."},
        {"simd_min(a, text);", "13", "`simd_min` needs a SIMD value, and a `string` is not one."},
        {"simd_min(a, w);", "1", "`simd128<f32>` and `simd256<f32>` cannot be converted to the same type."},
        {"simd_min(b, 1.5);", "13", "A `f64` would be rounded for the elements of a `simd128<i32>`. Use an integer."},
        {"simd_select(b, a, a);", "13", "The mask must be a `simd128<u32>`, and a `simd128<i32>` is not one."},
        {"simd_select(m, s, s);", "13", "The mask must be a `simd128<u16>`, and a `simd128<u32>` is not one."},
        {"simd_cast(a);", "1", "`simd_cast` needs one SIMD type without modifiers between `<` and `>`, such as `simd_cast<simd128<f32>>(...)`."},
        {"simd_cast<i32>(a);", "1", "`simd_cast` needs one SIMD type without modifiers between `<` and `>`, such as `simd_cast<simd128<f32>>(...)`."},
        {"simd_cast<ref simd128<f32>>(a);", "1", "`simd_cast` needs one SIMD type without modifiers between `<` and `>`, such as `simd_cast<simd128<f32>>(...)`."}
    });
}

//see /docs/language/types/simd.md#shuffling
TEST(simd_expression, positions) {
    expect_statements({
        {"simd_shuffle(a, { 3, 2, 1, 0 });", "simd_shuffle[a @3 2 1 0]"},
        {"simd_shuffle(a, a, { 0, 4, 1, 7 });", "simd_shuffle[a a @0 4 1 7]"},
        {"const i32 k = 2; simd_shuffle(a, { k, k + 1, 0, 0 });", "(define k (= k 2)) simd_shuffle[a @2 3 0 0]"}
    });
    expect_messages({
        {"simd_shuffle(a, { 0, 1, 2, 4 });", "28", "Each position must be an integer from 0 to 3 that is known during compilation."},
        {"simd_shuffle(a, a, { 0, 1, 2, 8 });", "31", "Each position must be an integer from 0 to 7 that is known during compilation."},
        {"simd_shuffle(a, { 0, 1, 2, n });", "28", "Each position must be an integer from 0 to 3 that is known during compilation."},
        {"simd_shuffle(a, { 0, 1, 2, -1 });", "28", "Each position must be an integer from 0 to 3 that is known during compilation."},
        {"simd_shuffle(a, { 0, 1, 2, 1.0 });", "28", "Each position must be an integer from 0 to 3 that is known during compilation."},
        {"simd_shuffle(a, n);", "17", "Each position must be an integer from 0 to 3 that is known during compilation."},
        {"simd_shuffle(a, { 0, 1 });", "17", "The number of positions is 2, but the result has 4 elements."},
        {"simd_shuffle(a, b, { 0, 1, 2, 3 });", "1", "`simd128<f32>` and `simd128<i32>` cannot be converted to the same type."}
    });
    expect_errors("func g<T>(simd128<T> v) { simd_shuffle(v, { sizeof(T) - 4, 0, 0, 0 }); } func f(simd128<i32> v) { g(v); }", "");
}

//see /docs/language/types/simd.md#loading-and-storing
TEST(simd_expression, loading_and_storing) {
    expect_statements({
        {"simd_load<simd128<f32>>(items, n);", "simd_load[items n]"},
        {"simd_load<simd128<f32>>(p, 1) * 2;", "(* simd_load[p 1] simd128<f32>(2))"},
        {"simd_load<simd128<f32>>(fixed_items, 0);", "simd_load[fixed_items 0]"},
        {"simd_load<simd128<f32>>(six, 2);", "simd_load[six 2]"},
        {"simd_store(items, n, a * 2);", "simd_store[items n (* a simd128<f32>(2))]"},
        {"simd_store(p, 0, a);", "simd_store[p 0 a]"}
    });
    expect_messages({
        {"simd_load<simd128<f32>>(six, 3);", "30", "This index is out of bounds."},
        {"simd_load<simd256<f32>>(six, 0);", "30", "This index is out of bounds."},
        {"simd_load<simd128<i32>>(items, 0);", "25", "The first value of `simd_load` must be an array of `i32`, or a `ptr` to one."},
        {"simd_load<simd128<f32>>(list, 0);", "25", "The first value of `simd_load` must be an array of `f32`, or a `ptr` to one."},
        {"simd_load<simd128<f32>>(a, 0);", "25", "The first value of `simd_load` must be an array of `f32`, or a `ptr` to one."},
        {"simd_load(items, 0);", "1", "`simd_load` needs one SIMD type without modifiers between `<` and `>`, such as `simd_load<simd128<f32>>(...)`."},
        {"simd_store(items, 0, n);", "22", "`simd_store` needs a SIMD value, and a `i32` is not one."},
        {"simd_store(items, 0, b);", "12", "The first value of `simd_store` must be an array of `i32`, or a `ptr` to one."}
    });
    //an invalid type has its own error, without a second one
    EXPECT_EQ(describe("simd_load<simd128<bool>>(items, 0);"), "2:11 The elements of a `simd128` must have an integer or floating-point type without modifiers, and `bool` is not one.\n");
    EXPECT_TRUE(describe("simd_store(fixed_items, 0, a);").contains("const")) << describe("simd_store(fixed_items, 0, a);");
    EXPECT_TRUE(describe("simd_load<simd128<f32>>(items, d);").starts_with("2:32 ")) << describe("simd_load<simd128<f32>>(items, d);");
    EXPECT_TRUE(describe("var x = simd_store(items, 0, a);").starts_with("2:")) << describe("var x = simd_store(items, 0, a);");
}
