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
        "@alias(simd128<f32>) struct vec4 { f32 x; f32 y; f32 z; f32 w; func sum() -> f32 { return x + this.y; } } "
        "@alias(simd128<f32>) struct color { f32 r; f32 g; f32 b; f32 a; } "
        "@alias(simd128<f32>) struct filled { f32 x; f32 y; f32 z; f32 w; constructor(f32 value) { x = value; } } "
        "@alias(u32[4]) struct version { u32 major; u32 minor; u32 patch; u32 build; } "
        "@alias(u32[4]) struct address { u32 a; u32 b; u32 c; u32 d; } "
        "struct point { f32 x; } "
        "func take(simd128<f32> v) { } func take_alias(vec4 v) { } func take_slice(u32[] v) { } func take_reference(ref simd128<f32> v) { } "
        "func which(vec4 v) -> i32 { return 1; } func which(simd128<f32> v) -> i64 { return 2; } "
        "func only_simd(simd128<f32> v) -> i32 { return 1; } func only_simd(simd128<i32> v) -> i64 { return 2; } "
        "func same<T>(T v) -> T { return v; } func first<T>(simd128<T> v) -> T { return v[0]; } func first_of<T>(T[] v) -> T { return v[0]; } ";

    constexpr std::string_view parameters =
        "(vec4 a, vec4 b, color c, filled f, simd128<f32> v, version n, version m, address d, u32[4] u, u32[] s, ref vec4 r, ptr vec4 p, ref version rn, const vec4 k, i32 i, bool is_set)";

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

    void expect_types(const examples &expressions) {
        for (const auto &[expression, expected] : expressions) {
            SCOPED_TRACE(expression);
            auto source = parse("var result = " + std::string(expression) + ";");
            EXPECT_EQ(source.describe_errors(), "");
            EXPECT_EQ(describe_type(source.get_function("test")->variables.back().type_declaration), expected);
        }
    }

    /// Each statement must give exactly one error, with this position in line 2 and this message.
    void expect_messages(const std::vector<std::tuple<std::string_view, std::string_view, std::string_view>> &statements) {
        for (const auto &[body, column, message] : statements) {
            SCOPED_TRACE(body);
            EXPECT_EQ(parse(body).describe_errors(), "2:" + std::string(column) + " " + std::string(message) + "\n");
        }
    }
}

//see /docs/language/types/aliases.md#defining-an-alias
TEST(alias_expression, fields) {
    expect_statements({
        {"a.x;", "(at a 0)"},
        {"a.w = 1;", "(= (at a 3) 1)"},
        {"a.y += i;", "(+= (at a 1) f32(i))"},
        {"r.z = 2;", "(= (at r 2) 2)"},
        {"p.y = 2;", "(= (at (at p 0) 1) 2)"},
        {"n.minor++;", "((at n 1) ++)"},
        {"rn.build = 1;", "(= (at rn 3) 1)"},
        {"(a + b).x;", "(at (+ a b) 0)"},
        {"ref u32 x := n.patch;", "(define x (:= x (at n 2)))"}
    });
    expect_types({{"a.x", "f32"}, {"n.major", "u32"}, {"k.x", "f32"}, {"p.x", "f32"}, {"a[1]", "f32"}, {"n[1]", "u32"}, {"p[1]", "vec4"}, {"p[1].x", "f32"}});
    expect_messages({
        {"ref f32 x := a.x;", "16", "An element of a SIMD value has no address, so a `ref f32` cannot refer to it. Copy it to a variable first."},
        {"n[4];", "3", "This index is out of bounds."},
        {"a[4];", "3", "This index is out of bounds."}
    });

    for (const std::string_view body : {"k.x = 1;", "a.q;", "c.x;", "ptr f32 x := a.x;"}) {
        SCOPED_TRACE(body);
        const auto errors = parse(body).describe_errors();
        EXPECT_TRUE(errors.starts_with("2:") && std::ranges::count(errors, '\n') == 1) << errors;
    }
}

TEST(alias_expression, fields_in_a_method) {
    auto source = parse("");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("vec4::sum")), "(return (+ (at this 0) (at this 1)))");
}

//see /docs/language/types/aliases.md#using-an-alias
TEST(alias_expression, lists) {
    expect_statements({
        {"vec4 q = { 1, 2, 3, 4 };", "(define q (= q vec4{1 2 3 4}))"},
        {"vec4 q = { y = 1, x = i, w = 2, z = 3 };", "(define q (= q vec4{(= y 1) (= x f32(i)) (= w 2) (= z 3)}))"},
        {"version q = { 1, 2, 3, 4 };", "(define q (= q version{1 2 3 4}))"},
        {"version q = { major = 1, patch = 3, minor = 4, build = 2 };", "(define q (= q version{(= major 1) (= patch 3) (= minor 4) (= build 2)}))"},
        {"a = { 1, 2, 3, 4 };", "(= a vec4{1 2 3 4})"},
        {"take_alias({ 1, 2, 3, 4 });", "take_alias[vec4{1 2 3 4}]"},
        {"vec4 q = vec4(2);", "(define q (= q vec4(2)))"},
        {"vec4 q;", "(define q)"}
    });
    expect_messages({
        {"vec4 q = { 1, 2, 3 };", "10", "The number of elements in this list is 3, which is not the size of `vec4`."},
        {"version q = { 1, 2, 3, 4, 5 };", "13", "The number of elements in this list is 5, which is not the size of `version`."},
        {"filled q = { 1, 2, 3, 4 };", "12", "The type `filled` has a constructor, so it cannot be created with an initializer list."},
        {"vec4 q = { };", "10", "The field `x` of `vec4` has no default value, so it must be in this list."},
        {"vec4 q = { x = 1, y = 2, z = 3 };", "10", "The field `w` of `vec4` has no default value, so it must be in this list."},
        {"filled q = { x = 1 };", "12", "The type `filled` has a constructor, so it cannot be created with an initializer list."}
    });
}

TEST(alias_expression, results) {
    expect_types({
        {"a + b", "vec4"},
        {"a * 2", "vec4"},
        {"2 * a", "vec4"},
        {"a * v", "vec4"},
        {"v * a", "vec4"},
        {"v * v", "simd128<f32>"},
        {"-a", "vec4"},
        {"r + k", "vec4"},
        {"a < b", "simd128<u32>"},
        {"a == v", "simd128<u32>"},
        {"simd_sqrt(a)", "vec4"},
        {"simd_max(a, v)", "vec4"},
        {"simd_max(v, a)", "vec4"},
        {"simd_max(1, a).x", "f32"},
        {"simd_sum(a)", "f32"},
        {"simd_select(a < b, v, a)", "vec4"},
        {"simd_shuffle(a, { 3, 2, 1, 0 })", "vec4"},
        {"is_set ? a : v", "vec4"},
        {"is_set ? v : a", "vec4"},
        {"is_set ? n : u", "version"},
        {"lengthof(a)", "u64"},
        {"lengthof(n)", "u64"}
    });
    expect_statements({{"a += v;", "(+= a vec4(v))"}, {"v += a;", "(+= v a)"}, {"a *= 2;", "(*= a vec4(2))"}});
    expect_messages({
        {"a + c;", "3", "`vec4` and `color` cannot be converted to the same type."},
        {"a += c;", "3", "`vec4` and `color` cannot be converted to the same type."},
        {"a == c;", "3", "`vec4` and `color` cannot be converted to the same type."},
        {"simd_max(a, c);", "1", "`vec4` and `color` cannot be converted to the same type."},
        {"is_set ? a : c;", "8", "`vec4` and `color` cannot be converted to the same type."}
    });

    for (const std::string_view body : {"n + m;", "n == m;", "a % b;", "if (a == b) { }", "a++;", "simd_sum(n);"}) {
        SCOPED_TRACE(body);
        const auto errors = parse(body).describe_errors();
        EXPECT_TRUE(errors.starts_with("2:") && std::ranges::count(errors, '\n') == 1) << errors;
    }
}

//see /docs/language/types/aliases.md#conversions
TEST(alias_expression, conversions) {
    expect_statements({
        {"simd128<f32> q = a;", "(define q (= q a))"},
        {"vec4 q = v;", "(define q (= q v))"},
        {"u32[4] q = n;", "(define q (= q n))"},
        {"version q = u;", "(define q (= q u))"},
        {"n = u;", "(= n u)"},
        {"u = n;", "(= u n)"},
        {"take(a);", "take[a]"},
        {"take_alias(v);", "take_alias[v]"},
        {"take_slice(n);", "take_slice[n]"},
        {"take_reference(a);", "take_reference[a]"},
        {"ref simd128<f32> q := a;", "(define q (:= q a))"},
        {"ref vec4 q := v;", "(define q (:= q v))"},
        {"ptr simd128<f32> q := a;", "(define q (:= q a))"},
        {"ptr simd128<f32> q := p;", "(define q (:= q p))"},
        {"color(a);", "color(a)"},
        {"vec4(v);", "vec4(v)"},
        {"filled(v);", "filled(v)"},
        {"filled(a);", "filled(a)"},
        {"address(n);", "address(n)"},
        {"version(u);", "version(u)"},
        {"simd128<i32>(a);", "simd128<i32>(a)"},
        {"simd128<f32>(a);", "simd128<f32>(a)"}
    });
    expect_types({{"color(a)", "color"}, {"filled(a.x)", "filled"}, {"filled(v)", "filled"}, {"address(n)", "address"}, {"simd_cast<vec4>(simd128<i32>(1))", "vec4"}});

    for (const std::string_view body : {"vec4 q = c;", "a = c;", "take_alias(c);", "ref color q := a;", "ptr color q := p;", "n = d;", "version q = d;", "point(a);", "vec4(n);", "version(1);", "const ref vec4 q := c;"}) {
        SCOPED_TRACE(body);
        const auto errors = parse(body).describe_errors();
        EXPECT_TRUE(errors.starts_with("2:") && std::ranges::count(errors, '\n') == 1) << errors;
    }
}

TEST(alias_expression, overloading) {
    expect_types({{"which(a)", "i32"}, {"which(v)", "i64"}, {"only_simd(a)", "i32"}});
}

TEST(alias_expression, generic_functions) {
    expect_types({{"same(a)", "vec4"}, {"same(n)", "version"}, {"first(a)", "f32"}, {"first_of(n)", "u32"}, {"first<f32>(a)", "f32"}});
}

//a value without a constant is no default value
TEST(alias_expression, default_values) {
    expect_errors("struct line { vec4 from = { 1, 2, 3, 4 }; vec4 to = vec4(5); } @alias(simd128<f32>) struct vec4 { f32 x; f32 y = 2; f32 z = 3; f32 w = 1; } "
                  "func g(vec4 a = { 1, 2, 3, 4 }, vec4 b = { x = 1 }, vec4 c = vec4(2), vec4 d = vec4()) { } func f() { g(); }", "");

    for (const std::string_view value : {"vec4(1)", "vec4(1, 2)"}) {
        SCOPED_TRACE(value);
        const parsed_source source(shade::cstring(("@alias(simd128<f32>) struct vec4 { f32 x; f32 y; f32 z; f32 w; constructor(f32 a, f32 b = 2) { } } func g(vec4 v = " + std::string(value) + ") { }").c_str()));
        EXPECT_EQ(get_only_error_message(source), "Expected a constant expression. Only literals, constants, `sizeof`, enum values, integer conversions and calculations with them can be used.");
    }
}

//see /docs/language/functions.md#external-functions
TEST(alias_expression, exchanged_types) {
    expect_errors("@alias(simd128<f32>) struct vec4 { f32 x; f32 y; f32 z; f32 w; }\n@external_c(library = \"c\")\nref func f(vec4 v);", "3:12 There is a SIMD value in the type `vec4`, so it cannot be exchanged with C or the host.\n");
    const std::string pair = "@alias(u32[2]) struct pair { u32 x; u32 y; }\n";
    expect_errors(pair + "@external_host func f(pair v) -> pair; @external_c(library = \"c\") ref func g(pair v, ref pair r);", "");
    //C has no fixed array as a result
    const std::string external_array = "@external_c(library = \"c\") ref func g() -> ";
    EXPECT_EQ(get_only_error_message(parsed_source(shade::cstring((pair + external_array + "pair;").c_str()))), get_only_error_message(parsed_source(shade::cstring((external_array + "u32[2];").c_str()))));
}

//a program with a mistake never ends the compiler
TEST(alias_expression, damaged_source) {
    expect_no_crash_if_damaged("@alias(simd128<f32>) struct vec4 { f32 x; f32 y; f32 z; f32 w = 1; func sum() -> f32 { return x + this.y; } } "
                               "func f(vec4 a, simd128<f32> v, bool b) -> vec4 { a.x = v[0]; vec4 c = { x = 1, y = 2, z = a.sum() }; c = vec4(v); return b ? a * c : v; }");
    expect_no_crash_if_damaged("@alias(u32[2]) struct pair { u32 x; u32 y; constructor(u32 a) { x = a; } } func f(pair a, u32[2] v) -> u32 { a = v; a = pair(3); u32[] s := a; return a.x + s[1]; }");
}

TEST(alias_expression, captured_fields) {
    const auto describe = [](const std::string_view capture) {
        return analyzed_source(shade::cstring(("@alias(simd128<i32>) struct ints { i32 a; i32 b; i32 c; i32 d; func g() { ref func() -> i32 f := [" + std::string(capture) + "]() -> i32 { return a; }; } }").c_str())).describe_errors();
    };
    EXPECT_EQ(describe("a"), "");
    EXPECT_EQ(describe("ref a"), "1:103 An element of a SIMD value has no address, so a `ref i32` cannot refer to it. Copy it to a variable first.\n");
}

//see /docs/language/functions.md#functions-as-values
TEST(alias_expression, captures) {
    expect_statements({
        {"ref func() -> f32 q := () -> f32 { return a.x; };", "(define q (:= q (lambda (:= a a))))"},
        {"ref func() -> u32 q := [n]() -> u32 { return n.major; };", "(define q (:= q (lambda (= n n))))"}
    });
}
