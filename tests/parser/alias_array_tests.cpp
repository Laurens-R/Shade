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

#include "../analysis/analyzed_source.hpp"

namespace {
    using examples = std::vector<std::pair<std::string_view, std::string_view>>;

    /// All on one line, so that the body of `f` is on line 2. A `version` is an alias of an array, and `filled` has a constructor.
    constexpr std::string_view declarations =
        "@alias(simd128<f32>) struct vec4 { f32 x; f32 y; f32 z; f32 w; } "
        "@alias(simd128<f32>) struct color { f32 r; f32 g; f32 b; f32 a; } "
        "@alias(simd128<f32>) struct filled { f32 x; f32 y; f32 z; f32 w; constructor(f32 value) { x = value; } } "
        "@alias(u32[4]) struct version { u32 major; u32 minor; u32 patch; u32 build; } "
        "@alias(u32[4]) struct address { u32 a; u32 b; u32 c; u32 d; } "
        "func take(simd128<f32>[] v) { } func take_alias(vec4[] v) { } func take_constant(const simd128<f32>[] v) { } func take_rows(u32[][4] v) { } func take_versions(version[] v) { } "
        "func which(vec4[] v) -> i32 { return 1; } func which(simd128<f32>[] v) -> i64 { return 2; } "
        "func first<T>(T[] v) -> T { return v[0]; } func first_element<T>(simd128<T>[] v) -> T { return v[0][0]; } func first_number<T>(T[][4] v) -> T { return v[0][0]; } ";

    constexpr std::string_view parameters =
        "(vec4[] a, const vec4[] k, color[] c, filled[] f, simd128<f32>[] s, simd128<u32>[] m, vec4[2] two, simd128<f32>[2] two_simd, version[] n, address[] d, u32[][4] u, version[3] three, u32[3][4] three_rows, ref vec4[] r, ref simd128<f32>[] rs, vec4 v, color single, i32 i, bool is_set)";

    /// Some of the type rules are only checked by the code analysis.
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

    /// The type of the variable `result` after this declaration.
    void expect_types(const examples &expressions) {
        for (const auto &[expression, expected] : expressions) {
            SCOPED_TRACE(expression);
            auto source = parse("var result " + std::string(expression) + ";");
            EXPECT_EQ(source.describe_errors(), "");
            EXPECT_EQ(describe_type(source.get_function("test")->variables.back().type_declaration), expected);
        }
    }

    /// The type of the value in `target = value;`.
    void expect_calculation(const std::string_view target, const std::string_view value, const std::string_view type) {
        SCOPED_TRACE(value);
        auto source = parse(std::string(target) + " = " + std::string(value) + ";");
        ASSERT_EQ(source.describe_errors(), "");
        EXPECT_EQ(source.get_function("test")->ast->front().get_child_node(1).related_type_expression->get_name().to_std_string_view(), type);
    }

    /// Each statement must give exactly one error.
    void expect_one_error(const std::vector<std::string_view> &statements) {
        for (const auto body : statements) {
            SCOPED_TRACE(body);
            const auto errors = parse(body).describe_errors();
            EXPECT_TRUE(errors.starts_with("2:") && std::ranges::count(errors, '\n') == 1) << errors;
        }
    }
}

//see /docs/language/types/aliases.md#conversions
TEST(alias_array, conversions) {
    expect_statements({
        {"take(a);", "take[a]"},
        {"take(two);", "take[two]"},
        {"take_alias(s);", "take_alias[s]"},
        {"take_alias(two_simd);", "take_alias[two_simd]"},
        {"take_constant(k);", "take_constant[k]"},
        {"take_rows(n);", "take_rows[n]"},
        {"take_rows(three);", "take_rows[three]"},
        {"take_versions(u);", "take_versions[u]"},
        {"take_versions(three_rows);", "take_versions[three_rows]"},
        {"simd128<f32>[] q := a;", "(define q (:= q a))"},
        {"s := a;", "(:= s a)"},
        {"a := s;", "(:= a s)"},
        {"a = s;", "(= a s)"},
        {"two = two_simd;", "(= two two_simd)"},
        {"two_simd = two;", "(= two_simd two)"},
        {"three = three_rows;", "(= three three_rows)"},
        {"two = s;", "(= two s)"},
        {"u = n;", "(= u n)"},
        {"owned vec4[] q := vec4[3]; owned simd128<f32>[] o <- q;", "(define q (:= q (new owned vec4[] 3))) (define o (<- o q))"},
        {"vec4[2] q = { v, { 1, 2, 3, 4 } };", "(define q (= q vec4[2]{v vec4{1 2 3 4}}))"},
        {"simd128<f32>[2] q = { v, s[0] };", "(define q (= q simd128<f32>[2]{v (at s 0)}))"}
    });
    expect_one_error({"c := a;", "a := c;", "a = c;", "take_alias(c);", "take_versions(d);", "n := d;", "take(k);", "s := k;", "color[2] q = two;", "r := rs;", "r := a;", "owned vec4[] q := vec4[3]; owned color[] o <- q;", "a := n;"});
}

TEST(alias_array, elements) {
    expect_statements({
        {"a[i].y = 2;", "(= (at (at a i) 1) 2)"},
        {"a[1][2] += 1;", "(+= (at (at a 1) 2) 1)"},
        {"n[i].patch++;", "((at (at n i) 2) ++)"},
        {"r[0].x = 1;", "(= (at (at r 0) 0) 1)"},
        {"a[0] = s[1];", "(= (at a 0) (at s 1))"},
        {"foreach (simd128<f32> q in a) { }", "(foreach (define q) a {})"},
        {"foreach (ref vec4 q in s) { }", "(foreach (define q) s {})"}
    });
    expect_types({{"= a[0]", "vec4"}, {"= a[0].x", "f32"}, {"= n[0]", "version"}, {"= n[0][1]", "u32"}, {":= is_set ? a : s", "vec4[]"}, {":= is_set ? s : a", "vec4[]"}, {":= is_set ? u : n", "version[]"}});
    expect_one_error({"foreach (color q in a) { }", "var q := is_set ? a : c;", "ref f32 q := a[0].x;"});
}

TEST(alias_array, functions) {
    expect_types({{"= which(a)", "i32"}, {"= which(two)", "i32"}, {"= which(s)", "i64"}, {"= first(a)", "vec4"}, {"= first(n)", "version"}, {"= first_element(a)", "f32"}, {"= first_number(n)", "u32"}, {"= first_number(three)", "u32"}});
}

//see /docs/language/types/simd.md#calculating-with-arrays
TEST(alias_array, calculations) {
    expect_calculation("a", "a * k", "vec4[]");
    expect_calculation("a", "s * 2 + a", "vec4[]");
    expect_calculation("a", "s * s", "simd128<f32>[]");
    expect_calculation("s", "a * v", "vec4[]");
    expect_calculation("s", "s * v", "vec4[]");
    expect_calculation("m", "a < s", "simd128<u32>[]");
    expect_calculation("a", "simd_select(a < 1, s, a)", "vec4[]");
    expect_calculation("a", "simd_sqrt(a)", "vec4[]");
    expect_calculation("two", "two + two_simd", "vec4[]");
    expect_calculation("c", "color(a)", "color[]");
    expect_calculation("c", "color(a * 2) * c", "color[]");
    expect_calculation("f", "filled(a)", "filled[]");
    expect_calculation("a", "simd_cast<vec4>(m)", "vec4[]");
    expect_statements({{"a *= v;", "(*= a v)"}, {"s += a;", "(+= s a)"}, {"a *= 2;", "(*= a vec4(2))"}, {"vec4[2] q = two * 2;", "(define q (= q (* two vec4(2))))"}});
    expect_one_error({"a = a * c;", "a = a * single;", "a *= c;", "a = c * 2;", "n = n + n;", "take(a * 2);", "owned vec4[] q := a * 2;", "a = filled(2) * f;", "simd_sum(a);"});
}

//see /docs/language/functions.md#exchanging-values-with-c
TEST(alias_array, exchanged_types) {
    constexpr std::string_view pair = "@alias(u32[2]) struct pair { u32 x; u32 y; }\n";
    expect_errors(std::string(pair) + "@external_host func f(pair[] v); @external_c(library = \"c\") ref func g(pair[] v, pair[3] w);", "");
    EXPECT_TRUE(get_only_error_message(parsed_source("@alias(simd128<f32>) struct vec4 { f32 x; f32 y; f32 z; f32 w; } @external_host func f(vec4[] v);")).contains("SIMD"));
}

//a program with a mistake never ends the compiler
TEST(alias_array, damaged_source) {
    expect_no_crash_if_damaged("@alias(simd128<f32>) struct vec4 { f32 x; f32 y; f32 z; f32 w; } @alias(u32[2]) struct pair { u32 x; u32 y; } func g(u32[][2] v) { } "
                               "func f(vec4[] a, simd128<f32>[] s, pair[3] n, bool b) { s := b ? a : s; a[0].x = 1; a *= a[1]; a = s * a; g(n); foreach (ref vec4 v in s) { } }");
}
