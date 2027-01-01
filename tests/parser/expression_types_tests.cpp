//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/type_expression.hpp>
#include <shared/utils/cstring.hpp>

#include "../analysis/analyzed_source.hpp"
#include "parsed_source.hpp"

static constexpr std::string_view definitions = R"(
    struct point { i32 x; }
    struct pair<A, B> { A first; B second; }
    struct list<T> {
        T[] items;
        func map<U>(ref func(T) -> U f) -> U[] { }
        func pick<U>(U x) -> T { }
        func combine<U>(pair<T, U> x) -> U { }
    }
    func max<T>(T a, T b) -> T { }
    func first<T>(T[] items) -> T { }
    func add<T>(T[] items, T x) -> T { }
    func show<T>(T x) -> T { }
    func same<T>(T a, T b) -> T { }
    func swap<T>(ref T a, ref T b) -> ref T { }
    func map<T, U>(T[] items, ref func(T) -> U f) -> U[] { }
    func empty<T>() -> T[] { }
    func convert<To, From>(From x) -> To { }
    func count<T>(T x) -> i32 { }
    func get_first<A>(pair<A, i32> x) -> A { }
    func text(i32 x) -> string { }
    func wide(i64 x) -> string { }
    func nothing() { }
)";

static constexpr std::string_view parameters =
    "i32 a, i64 b, u8 u, u32 c, f32 f, f64 d, bool t, string s, point p, ref point r, ref i32 q, ref i32 z, ptr i32 k, i32[] n, i32[3] v, const i32 e, list<i32> l, pair<string, i32> x, pair<string, i64> y, owned i32[] w, ref func(i32) -> string h";

/// The AST and the type of an expression, such as `(+ i64(a) b) : i64`.
static std::string describe(const std::string_view function, const std::string_view expression) {
    parsed_source source(shade::cstring((std::string(definitions) + function + " { " + expression + "; }").c_str()));

    if (!source.context.get_errors().empty()) {
        return "<error> " + get_only_error_message(source);
    }

    const auto &node = source.get_function("f")->ast->at(0);

    return describe_node(node) + " : " + describe_type_of(node);
}

static void expect_types(const std::vector<std::pair<std::string_view, std::string_view>> &expressions) {
    for (const auto &[expression, expected] : expressions) {
        SCOPED_TRACE(expression);
        EXPECT_EQ(describe(std::string("func f(") + parameters + ")", expression), expected);
    }
}

/// Every expression must give one error, with exactly this message.
static void expect_error_in_each_expression(const std::string_view message, const std::vector<std::string_view> &expressions) {
    for (const std::string_view expression : expressions) {
        SCOPED_TRACE(expression);
        EXPECT_EQ(describe(std::string("func f(") + parameters + ")", expression), std::string("<error> ") + message);
    }
}

static std::string cannot_use(const std::string &type) {
    return "This operator cannot be used with the type `" + type + "`.";
}

static std::string cannot_convert(const std::string &from, const std::string &to) {
    return "A value of the type `" + from + "` cannot be converted to `" + to + "` automatically.";
}

static std::string no_common_type(const std::string &first, const std::string &second) {
    return "`" + first + "` and `" + second + "` cannot be converted to the same type.";
}

static std::string does_not_fit(const std::string &type) {
    return "This number does not fit in the type `" + type + "`.";
}

static std::string result_does_not_fit(const std::string &type) {
    return "The result of this calculation does not fit in the type `" + type + "`.";
}

static std::string cannot_be_null(const std::string &type) {
    return "A value of the type `" + type + "` cannot be null.";
}

static std::string cannot_refer_to_null(const std::string &type, const std::string &underlying_type) {
    return "A `" + type + "` refers to a `" + underlying_type + "`, which cannot be null. Use `:==` or `!==` to compare the address.";
}

static std::string always_has_an_address(const std::string &type) {
    return "The address of a `" + type + "` is never null. Only that of a `ref`, `ptr` or dynamic array can be compared with `null`.";
}

static std::string cannot_derive(const std::string &parameter) {
    return "The generic argument `" + parameter + "` cannot be derived from this call.";
}

static std::string cannot_convert_explicitly(const std::string_view from, const std::string_view to) {
    return std::string("A value of the type `") + from + "` cannot be converted to `" + to + "`.";
}

static constexpr std::string_view address_without_type = "The type of the value at this address is not known. Assign the address to a `ptr` first.";
static constexpr std::string_view null_without_type = "`null` has no type here, because nothing around it determines one.";
static constexpr std::string_view value_without_address = "This value has no address, because it is not stored anywhere. Only a variable, field, element or reference can be compared with `:==` and `!==`.";
static constexpr std::string_view no_value = "This function does not return a value, so its result cannot be used.";

//see /docs/language/expressions.md#operands-of-different-types
TEST(expression_types, operands_of_different_types) {
    expect_types({
        {"a + b", "(+ i64(a) b) : i64"}, {"b - a", "(- b i64(a)) : i64"}, {"a * f", "(* f32(a) f) : f32"}, {"f / d", "(/ f64(f) d) : f64"}, {"a + q", "(+ a q) : i32"},
        {"b + t", "(+ b i64(t)) : i64"}, {"b == t", "(== b i64(t)) : bool"}, {"t == t", "(== t t) : bool"}, {"a < b", "(< i64(a) b) : bool"}, {"u & a", "(& i32(u) a) : i32"}
    });
    expect_error_in_each_expression(no_common_type("i32", "u32"), {"a + c", "a == c"});
    expect_error_in_each_expression(cannot_use("bool"), {"t + t"});
    expect_error_in_each_expression(cannot_use("f32"), {"f & a", "f | f"});
}

//see /docs/language/expressions.md#bitwise-operators
TEST(expression_types, shifts) {
    expect_types({{"a << b", "(<< a b) : i32"}, {"u >> c", "(>> u c) : u8"}, {"a << 3", "(<< a 3) : i32"}});
    expect_error_in_each_expression(cannot_use("f32"), {"f << a", "a >> f"});
}

//see /docs/language/expressions.md#bitwise-operators
TEST(expression_types, bitwise_operators_with_a_bool) {
    expect_types({
        {"a & t", "(& a i32(t)) : i32"}, {"t | b", "(| i64(t) b) : i64"}, {"u ^ t", "(^ u u8(t)) : u8"},
        {"a << t", "(<< a i32(t)) : i32"}, {"t << a", "(<< i32(t) a) : i32"}, {"t >> b", "(>> i64(t) b) : i64"}, {"t << q", "(<< i32(t) q) : i32"}, {"t << 3", "(<< i64(t) 3) : i64"}
    });
    expect_error_in_each_expression(cannot_use("bool"), {"t & t", "t | t", "t ^ t", "t << t", "t >> t", "~t"});
    expect_error_in_each_expression(cannot_use("f32"), {"t & f", "f | t", "t << f", "f >> t"});
}

//see /docs/language/types/conversions.md#types-of-literals
TEST(expression_types, literals) {
    expect_types({
        {"a * 2", "(* a 2) : i32"}, {"1 + u", "(+ 1 u) : u8"}, {"u + (200 + 55)", "(+ u (+ 200 55)) : u8"}, {"f + 1.5", "(+ f 1.5) : f32"}, {"d + 1", "(+ d 1) : f64"}, {"a + -1", "(+ a (- 1)) : i32"},
        {"1 + 2", "(+ 1 2) : i64"}, {"1.5 + 2", "(+ 1.5 2) : f64"}, {"u + 'b'", "(+ u 98) : u8"}
    });
    expect_error_in_each_expression(does_not_fit("u8"), {"u + 300"});
    expect_error_in_each_expression(result_does_not_fit("u8"), {"u + (255 + 1)"});
    expect_error_in_each_expression(result_does_not_fit("u32"), {"c + -1"});

    parsed_source source("func f(u8 u) { u + (200 + 55); }");
    const auto &calculation = source.get_function("f")->ast->at(0).get_child_node(1);

    for (const auto *node : std::vector<const shade::ast_node *>{&calculation, &calculation.get_child_node(0), &calculation.get_child_node(1)}) {
        EXPECT_EQ(describe_type(*node->related_type_expression), "u8");
    }
}

//the literals get the type before the calculation, so `1 / 2` is 0.5 for an f64 and 0 for an i32
TEST(expression_types, calculation_with_only_literals) {
    for (const std::string_view type : {"f64", "f32", "i32"}) {
        SCOPED_TRACE(type);
        parsed_source source(shade::cstring((std::string("func f(") + type + " x) { x * (1 / 2); }").c_str()));
        ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

        const auto &node = source.get_function("f")->ast->at(0);
        EXPECT_EQ(describe_node(node), "(* x (/ 1 2))");
        const auto &division = node.get_child_node(1);

        for (const auto *part : std::vector<const shade::ast_node *>{&node, &division, &division.get_child_node(0), &division.get_child_node(1)}) {
            EXPECT_EQ(describe_type(*part->related_type_expression), type);
        }
    }
}

//see /docs/language/types/primitive-types.md#strings
TEST(expression_types, strings) {
    expect_types({
        {"\"total: \" + 5", "(+ \"total: \" string(5)) : string"}, {"1 + 2 + \"a\"", "(+ string((+ 1 2)) \"a\") : string"}, {"\"a\" + 1 + 2", "(+ (+ \"a\" string(1)) string(2)) : string"},
        {"s + t", "(+ s string(t)) : string"}, {"\"a\" + u", "(+ \"a\" string(u)) : string"}, {"s == \"a\"", "(== s \"a\") : bool"}, {"s < s", "(< s s) : bool"}
    });
    expect_error_in_each_expression(cannot_use("string"), {"s - s", "s * 2"});

    //a character literal is joined as the character, so it is not a number that is converted
    parsed_source source("func f() { \"a\" + 'b'; }");
    const auto &character = source.get_function("f")->ast->at(0).get_child_node(1);
    EXPECT_EQ(character.type, shade::ast_node_types::constant_value);
    EXPECT_EQ(describe_type(*character.related_type_expression), "string");
}

//see /docs/language/expressions.md#arithmetic-operators
TEST(expression_types, unary_operators) {
    expect_types({{"-a", "(- a) : i32"}, {"-d", "(- d) : f64"}, {"-q", "(- q) : i32"}, {"~u", "(~ u) : u8"}});
    expect_error_in_each_expression(cannot_use("u32"), {"-c"});
    expect_error_in_each_expression(cannot_use("bool"), {"-t"});
    expect_error_in_each_expression(cannot_use("string"), {"-s"});
    expect_error_in_each_expression(cannot_use("f32"), {"~f"});
}

//see /docs/language/expressions.md#logical-operators
TEST(expression_types, logical_operators) {
    expect_types({
        {"a && t", "(&& bool(a) t) : bool"}, {"r || k", "(|| bool(r) bool(k)) : bool"}, {"!s", "(! bool(s)) : bool"}, {"!n", "(! bool(n)) : bool"}, {"!d", "(! bool(d)) : bool"}
    });
    expect_error_in_each_expression(cannot_convert("point", "bool"), {"!p", "t && p"});
    expect_error_in_each_expression(null_without_type, {"!null"});
}

//see /docs/language/expressions.md#arithmetic-operators
TEST(expression_types, struct_is_not_an_arithmetic_operand) {
    expect_types({{"p.x + 1", "(+ p.x 1) : i32"}, {"r.x + 1", "(+ r.x 1) : i32"}});
    expect_error_in_each_expression(cannot_use("point"), {"p + 1", "1 + p", "p + p", "r + 1", "p - 1", "p * 2", "p / 2", "p % 2", "s + p"});
}

//see /docs/language/structs.md#comparing
TEST(expression_types, structs_cannot_be_compared) {
    expect_error_in_each_expression(cannot_use("point"), {"p == p", "p != p"});
}

//see /docs/language/expressions.md#comparison-operators
TEST(expression_types, arrays_and_functions_cannot_be_compared) {
    expect_error_in_each_expression(cannot_use("i32[]"), {"n == n", "n != n", "n < n", "n == w", "n == 1"});
    expect_error_in_each_expression(cannot_use("owned i32[]"), {"w == w", "w == n"});
    expect_error_in_each_expression(cannot_use("i32[3]"), {"v == v", "v >= v"});
    expect_error_in_each_expression(cannot_use("ref func(i32) -> string"), {"h == h", "h != text", "text == text", "h > h"});
    expect_types({
        {"n[0] == v[0]", "(== (at n 0) (at v 0)) : bool"}, {"w :== null", "(:== w null) : bool"}, {"null !== h", "(!== null h) : bool"}, {"n :== w", "(:== n w) : bool"}, {"w :== w", "(:== w w) : bool"}, {"h :== h", "(:== h h) : bool"}
    });
}

//see /docs/language/expressions.md#arithmetic-operators and /docs/language/expressions.md#bitwise-operators
TEST(expression_types, arrays_and_structs_in_a_calculation) {
    expect_error_in_each_expression(cannot_use("i32[]"), {"n + 1", "1 + n", "n + n", "w - 1", "w ^ 1", "~w", "n * 2", "n / 2", "n % 2", "s + n", "-n", "n & 1", "1 | n", "~n", "n << 1", "1 >> n"});
    expect_error_in_each_expression(cannot_use("i32[3]"), {"v + v", "v & v"});
    expect_error_in_each_expression(cannot_use("point"), {"p & 1", "1 | p", "p ^ p", "r & 1", "~p", "~r", "p << 1", "1 >> p"});
    expect_types({{"n[0] + 1", "(+ (at n 0) 1) : i32"}, {"p.x & 1", "(& p.x 1) : i32"}});
}

//see /docs/language/types/references.md#null
TEST(expression_types, comparison_with_null) {
    expect_types({
        {"s == null", "(== s null) : bool"}, {"null != s", "(!= null s) : bool"}, {"n :== null", "(:== n null) : bool"}, {"w !== null", "(!== w null) : bool"},
        {"r :== null", "(:== r null) : bool"}, {"null !== r", "(!== null r) : bool"}, {"q :== null", "(:== q null) : bool"}, {"k !== null", "(!== k null) : bool"}, {"w :== null", "(:== w null) : bool"}
    });
    expect_error_in_each_expression("A dynamic array is a reference. Use `:==` or `!==` to compare it with `null`.", {"n == null", "null != w"});
    expect_error_in_each_expression(cannot_refer_to_null("ref point", "point"), {"r == null", "null != r"});
    expect_error_in_each_expression(cannot_refer_to_null("ref i32", "i32"), {"q == null"});
    expect_error_in_each_expression(cannot_refer_to_null("ptr i32", "i32"), {"k != null"});
    expect_error_in_each_expression(cannot_be_null("ref func(i32) -> string"), {"h == null"});
    expect_error_in_each_expression(cannot_be_null("i32"), {"a == null", "null != a"});
    expect_error_in_each_expression(cannot_be_null("f64"), {"d == null"});
    expect_error_in_each_expression(cannot_be_null("bool"), {"t != null"});
    expect_error_in_each_expression(cannot_be_null("point"), {"p == null"});
    expect_error_in_each_expression(cannot_be_null("i32[3]"), {"v == null"});
    expect_error_in_each_expression(cannot_be_null("i64"), {"5 == null"});
    expect_error_in_each_expression(always_has_an_address("i32"), {"a :== null", "null !== a"});
    expect_error_in_each_expression(always_has_an_address("string"), {"s :== null"});
    expect_error_in_each_expression(always_has_an_address("point"), {"p !== null"});
    expect_error_in_each_expression(null_without_type, {"null == null", "null :== null", "null !== null"});
}

//see /docs/language/types/references.md#comparing-references
TEST(expression_types, reference_comparison) {
    expect_types({
        {"q :== z", "(:== q z) : bool"}, {"q !== z", "(!== q z) : bool"}, {"q :== k", "(:== q k) : bool"},
        //everything that is stored has an address of its own
        {"a :== a", "(:== a a) : bool"}, {"q :== a", "(:== q a) : bool"}, {"a !== q", "(!== a q) : bool"}, {"s :== s", "(:== s s) : bool"}, {"p :== r", "(:== p r) : bool"}, {"q :== p.x", "(:== q p.x) : bool"}, {"n[0] :== q", "(:== (at n 0) q) : bool"},
        //next to a `ptr`, an integer literal is a raw address
        {"k :== 5", "(:== k 5) : bool"}, {"0xFFFF !== k", "(!== 0xFFFF k) : bool"}
    });
    expect_error_in_each_expression(no_common_type("i32", "point"), {"q :== r", "a :== p"});
    expect_error_in_each_expression(no_common_type("i32", "i64"), {"q :== b"});
    expect_error_in_each_expression(value_without_address, {"q :== 5", "5 :== q", "a :== 5", "q :== a + 1", "a + 1 !== q", "k :== a + 1", "s :== \"a\"", "k :== 1.5", "q :== count(a)", "p :== point()", "q :== point().x"});
}

//see /docs/language/functions.md#return-type
TEST(expression_types, function_without_a_value) {
    expect_types({{"nothing()", "nothing[] : <void>"}});
    expect_error_in_each_expression(no_value, {"nothing() + 1", "!nothing()", "nothing() == null"});
}

//see /docs/language/generics/calls.md#calling-a-generic-function
TEST(expression_types, derived_generic_arguments) {
    expect_types({
        {"max(1, 2)", "max[1 2] : i64"}, {"max(a, b)", "max[a b] : i64"}, {"max(a, 2)", "max[a 2] : i32"}, {"show(r)", "show[r] : point"}, {"show(e)", "show[e] : i32"},
        {"first(n)", "first[n] : i32"}, {"add(n, 5)", "add[n 5] : i32"}, {"add(n, d)", "add[n d] : i32"}, {"same(s, null)", "same[s null] : string"}, {"same(null, s)", "same[null s] : string"},
        {"swap(q, z)", "swap[q z] : ref i32"}, {"swap(e, e)", "swap[e e] : const ref i32"}, {"map(n, text)", "map[n text] : string[]"}, {"get_first(x)", "get_first[x] : string"},
        {"max(a, b) + 1", "(+ max[a b] 1) : i64"}, {"max(p, p).x", "max[p p].x : i32"}
    });
    expect_error_in_each_expression(no_common_type("i32", "u32"), {"max(a, c)"});
    expect_error_in_each_expression(no_common_type("point", "i32"), {"max(p, a)"});
    expect_error_in_each_expression(cannot_convert("i64", "i32"), {"add(n, b)"});
    expect_error_in_each_expression(cannot_convert("f64", "i32"), {"add(n, 2.5)"});
    expect_error_in_each_expression("A generic argument cannot be both `i32` and `i64`.", {"map(n, wide)", "swap(q, b)"});
    expect_error_in_each_expression(cannot_convert("i32", "T[]"), {"first(a)"});
    expect_error_in_each_expression(cannot_convert("i64", "i32"), {"get_first(y)"});
    expect_error_in_each_expression(cannot_derive("T"), {"show(null)", "empty()"});
    expect_error_in_each_expression(cannot_derive("To"), {"convert(d)"});
}

TEST(expression_types, derived_generic_arguments_of_methods) {
    expect_types({{"l.map(text)", "l.map[text] : string[]"}, {"l.pick(s)", "l.pick[s] : i32"}, {"l.map(text)[0]", "(at l.map[text] 0) : string"}});
    expect_error_in_each_expression(cannot_convert("i64", "i32"), {"l.map(wide)"});
    expect_error_in_each_expression(cannot_derive("U"), {"l.pick(null)"});
}

//see /docs/compiler/type-checker.md#generic-code
TEST(expression_types, generic_code) {
    for (const auto &[expression, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"g + 1", "(+ g 1) : <unknown>"}, {"-g", "(- g) : <unknown>"}, {"g + 1 + a", "(+ (+ g 1) a) : <unknown>"}, {"g == null", "(== g null) : bool"}, {"!g", "(! g) : bool"},
        {"g && a", "(&& g bool(a)) : bool"}, {"max(g, a)", "max[g a] : <unknown>"}, {"first(h)", "first[h] : T"}, {"count(g)", "count[g] : i32"},
        //T can be a SIMD type, and a comparison then gives a mask
        {"g == g", "(== g g) : <unknown>"}, {"g < 1", "(< g 1) : <unknown>"}, {"g == s", "(== g s) : bool"},
        //T can be an i32, so this is not an error
        {"get_first(m)", "get_first[m] : <unknown>"}, {"get_first(w)", "get_first[w] : T"},
        //an operand that is wrong whatever T is
        {"g + p", "<error> This operator cannot be used with the type `point`."}, {"g - s", "<error> This operator cannot be used with the type `string`."},
        {"g & d", "<error> This operator cannot be used with the type `f64`."}, {"g + nothing()", "<error> This function does not return a value, so its result cannot be used."}
    }) {
        SCOPED_TRACE(expression);
        EXPECT_EQ(describe("func f<T>(T g, T[] h, i32 a, f64 d, string s, point p, pair<string, T> m, pair<T, i32> w)", expression), expected);
    }
}

//see /docs/language/types/conversions.md#explicit-conversions
TEST(expression_types, explicit_conversions) {
    expect_types({
        {"i64(a)", "i64(a) : i64"}, {"i16(a)", "i16(a) : i16"}, {"u8(b)", "u8(b) : u8"}, {"u64(a)", "u64(a) : u64"}, {"i32(d)", "i32(d) : i32"}, {"f32(d)", "f32(d) : f32"}, {"f64(a)", "f64(a) : f64"},
        {"i32(t)", "i32(t) : i32"}, {"bool(a)", "bool(a) : bool"}, {"bool(s)", "bool(s) : bool"}, {"bool(r)", "bool(r) : bool"}, {"bool(n)", "bool(n) : bool"}, {"bool(k)", "bool(k) : bool"},
        {"string(a)", "string(a) : string"}, {"string(d)", "string(d) : string"}, {"string(t)", "string(t) : string"},
        //the value of a reference is converted, and a conversion to the same type remains visible
        {"u8(q)", "u8(q) : u8"}, {"u8(k)", "u8(k) : u8"}, {"i32(a)", "i32(a) : i32"}, {"string(s)", "string(s) : string"},
        {"f32(a + b) / 2", "(/ f32((+ i64(a) b)) 2) : f32"}, {"a + i32(b) * 2", "(+ a (* i32(b) 2)) : i32"}, {"-i64(c)", "(- i64(c)) : i64"}, {"i64(a) + c", "(+ i64(a) i64(c)) : i64"},
        {"i64(u8(a))", "i64(u8(a)) : i64"}, {"i32((b))", "i32(b) : i32"}, {"string(a)[0]", "(at string(a) 0) : char"}, {"text(i32(b))", "text[i32(b)] : string"}, {"n[i32(b)]", "(at n i32(b)) : i32"}, {"max(i64(a), b)", "max[i64(a) b] : i64"}
    });

    for (const std::string_view type : {"i32", "u8", "f64"}) {
        expect_error_in_each_expression(cannot_convert_explicitly("string", type), {(std::string(type) + "(s)").c_str(), (std::string(type) + "(\"12\")").c_str()});
        expect_error_in_each_expression(cannot_convert_explicitly("point", type), {(std::string(type) + "(p)").c_str(), (std::string(type) + "(r)").c_str()});
    }

    expect_error_in_each_expression(cannot_convert_explicitly("point", "bool"), {"bool(p)"});
    expect_error_in_each_expression(cannot_convert_explicitly("i32[3]", "bool"), {"bool(v)"});
    expect_error_in_each_expression(cannot_convert_explicitly("i32[]", "string"), {"string(n)"});
    expect_error_in_each_expression(null_without_type, {"i32(null)", "bool(null)", "string(null)", "ptr(null)"});
    expect_error_in_each_expression(no_value, {"i32(nothing())"});
    expect_error_in_each_expression("A conversion needs exactly one value between the parentheses.", {"i32(a, b)", "ptr(a, b)", "string(1, 2, 3)"});
    expect_error_in_each_expression("Expected an address between the parentheses.", {"ptr()"});
    expect_error_in_each_expression("This value is not a function, so it cannot be called.", {"i32(a)(1)"});
}

/// The type of the value inside the conversion.
static std::string describe_converted_type(const std::string_view expression) {
    parsed_source source(shade::cstring((std::string("func f(u8 u) { ") + expression + "; }").c_str()));

    if (!source.context.get_errors().empty()) {
        return source.describe_errors();
    }

    return describe_type(*source.get_function("f")->ast->at(0).get_child_node(0).related_type_expression);
}

//a literal takes the target type if it fits, and otherwise its default type
TEST(expression_types, explicit_conversions_of_literals) {
    for (const auto &[expression, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"u8(5)", "u8"}, {"u8(300)", "i64"}, {"u8(200 + 100)", "i64"}, {"u8(200 + 50)", "u8"}, {"u8(-1)", "i64"}, {"i32(1.5)", "f64"}, {"i32(-1.5)", "f64"}, {"f64(1 / 2)", "f64"}, {"f32(1.5)", "f32"}, {"f32(1 << 2)", "i64"},
        {"u64(0xFFFFFFFFFFFFFFFF)", "u64"}, {"ptr(0xFFFFFFFFFFFFFFFF)", "u64"}, {"ptr(5)", "u64"}, {"ptr(-1)", "i64"}, {"string('b')", "string"}, {"string(98)", "i64"}, {"string(u)", "u8"}, {"u8('b')", "u8"}, {"i32(true)", "bool"}
    }) {
        SCOPED_TRACE(expression);
        EXPECT_EQ(describe_converted_type(expression), expected);
    }

    expect_error_in_each_expression(does_not_fit("i64"), {"i32(0xFFFFFFFFFFFFFFFF)", "string(0xFFFFFFFFFFFFFFFF)", "bool(0xFFFFFFFFFFFFFFFF)"});
    expect_error_in_each_expression("Division by zero.", {"i32(1 / 0)"});

    //the result is not a literal, so it does not take another type
    expect_error_in_each_expression(no_common_type("i32", "u32"), {"i32(5) + c"});
    expect_types({{"u8(5) + a", "(+ i32(u8(5)) a) : i32"}});
}

//a shift has the type of its left operand, so only a literal there takes the type of the context
TEST(expression_types, shifts_of_literals) {
    expect_types({
        {"1 << a", "(<< 1 a) : i64"}, {"a + (1 << b)", "(+ a (<< 1 b)) : i32"}, {"a | (1 << b | 2)", "(| a (| (<< 1 b) 2)) : i32"}, {"a + (~(1 << b))", "(+ a (~ (<< 1 b))) : i32"},
        {"a << b", "(<< a b) : i32"}, {"b + (a << 1)", "(+ b i64((<< a 1))) : i64"}
    });

    for (const auto &[expression, expected] : std::vector<std::pair<std::string_view, std::string_view>>{{"u8(1 << u)", "i64"}, {"i32(1 << u)", "i64"}, {"u8(1 << 2)", "u8"}}) {
        SCOPED_TRACE(expression);
        EXPECT_EQ(describe_converted_type(expression), expected);
    }

    expect_error_in_each_expression(does_not_fit("i32"), {"a + (4294967296 << a)"});
}

//a `bool` follows the number next to it, so with a literal, both take the type of the context
TEST(expression_types, literals_next_to_a_bool) {
    expect_types({
        {"t * 10", "(* i64(t) 10) : i64"}, {"a + t * 10", "(+ a (* i32(t) 10)) : i32"}, {"a + 10 * t", "(+ a (* 10 i32(t))) : i32"}, {"a + (t << 2)", "(+ a (<< i32(t) 2)) : i32"},
        {"d + t * 10", "(+ d (* f64(t) 10)) : f64"}, {"a + (t * 10 + t)", "(+ a (+ (* i32(t) 10) i32(t))) : i32"},
        //an explicit conversion, or another number, does determine the type
        {"a + i64(t) * 10", "(+ i64(a) (* i64(t) 10)) : i64"}, {"a + t * b", "(+ i64(a) (* i64(t) b)) : i64"}, {"a + (t << b)", "(+ i64(a) (<< i64(t) b)) : i64"}
    });
    expect_error_in_each_expression(does_not_fit("i32"), {"a + t * 4294967296"});
}

//see /docs/language/expressions.md#overflow
TEST(expression_types, overflow_that_the_compiler_can_calculate) {
    for (const auto &[code, position, type] : std::vector<std::tuple<std::string_view, std::string_view, std::string_view>>{
        {"const i32 m = 2147483647; i32 x = m + 1;", "1:37", "i32"},
        {"const u8 m = 200; const u8 n = 100; u8 x = m + n;", "1:46", "u8"},
        {"const u32 m = 1; var x = m - 2;", "1:28", "u32"},
        {"const i32 m = 2147483647; const i32 n = m + 1; i32 x = n + 1;", "1:43", "i32"},
        {"func f() -> i32 { const i32 m = 2147483647; return m * 2; }", "1:54", "i32"},
        {"const i32 m = -2147483648; var x = -m;", "1:36", "i32"},
        {"const i32 m = 1073741824; i32 x = m << 1;", "1:37", "i32"},
        {"const i32 m = 1; i32 x = m << -1;", "1:28", "i32"},
        {"const i32 m = 1; u8 x = 128 << m;", "1:29", "u8"},
        {"const u8 m = 255; func f(u8 x = m + 1) { }", "1:35", "u8"},
        {"const u8 m = 255; struct s { u8 x = m + 1; }", "1:39", "u8"},
        {"i32 x = i32(2147483647) + 1;", "1:25", "i32"},
        {"u8 x = u8(255) + u8(1);", "1:16", "u8"},
        {"i32 p; u64 x = sizeof(p) - 100;", "1:26", "u64"},
        {"i32 n = 5; const i32 m = 2147483647; i32 x = n * (m + 1);", "1:53", "i32"},
        {"const i32 m = 2147483647; i32 x = (m + 1) * 0;", "1:38", "i32"}
    }) {
        expect_analysis_errors(code, std::string(position) + " " + result_does_not_fit(std::string(type)) + "\n");
    }

    for (const std::string_view code : {
        //the value is only known when the program runs
        "i32 m = 2147483647; i32 x = m + 1;", "func f(const i32 m) -> i32 { return m + 2147483647; }", "const i32 m = 2147483647; i32 n = 1; i32 x = m + n;",
        "const i32 m = 2147483647; i32 n = 1; n += m;",
        //every step fits
        "const i32 m = 2147483647; i64 n = i64(m) + 1; i32 k = m - 1; i32 l = m + -1; i64 o = 1; o = m + o;", "const i32 m = 1; i32 x = m << 32; i32 y = m << -31;", "u8 x = u8(300);",
        //a calculation with floating-point numbers has infinity, and a remainder always fits
        "const f32 m = 3e38; f32 x = m * 10;", "const i32 m = -2147483648; i32 n = -1; i32 x = m % n; i32 y = m % -1;",
        //only a division by the literal 0 is an error
        "const i32 z = 0; i32 x = 5; i32 y = x / z; i32 w = 1 << (x / z); const i32 m = 1; i32 v = m / z; i32 u = 1 << (m / z);"
    }) {
        expect_analysis_errors(code, "");
    }

    expect_analysis_errors("func f<T>(T x) -> u64 { return sizeof(T) - 4; }\ni64 a = 1; i8 b = 1;\nf(a);", "");
}

//see /docs/language/expressions.md#division-by-zero
TEST(expression_types, division_by_the_literal_zero) {
    constexpr std::string_view function = "const i32 m = 1; func f(i32 a, u8 u, bool t, ref i32 r) { ";

    for (const std::string_view statement : {
        "a / 0;", "a % 0;", "a / 0x0;", "a / (0);", "a /= 0;", "a %= 0;", "u /= 0;", "r / 0;", "i32(1) / 0;", "1 / 0 + a;", "m / 0;",
        "i32 x = t / 0;", "i32 x = (1 << a) / 0;", "i32 x = (t ? 1 : 2) / 0;", "var x = (1 << a) / 0;"
    }) {
        const size_t column = function.length() + statement.find_first_of("/%") + 1;
        expect_analysis_errors(std::string(function) + std::string(statement) + " }", "1:" + std::to_string(column) + " Division by zero.\n");
    }

    for (const std::string_view statement : {
        "d / 0;", "d / 0.0;", "d % 0;", "d /= 0;", "a / 0.0;", "f64 x = 1 / 0;", "f64 x = t / 0;", "s = s + d / 0;", "i32 z; a / z;", "a / (3 - 3);"
    }) {
        expect_analysis_errors("func f(i32 a, f64 d, bool t, string s) { " + std::string(statement) + " }", "");
    }

    expect_analysis_errors("func f<T>(T x) { x / 0; }\nf64 a = 1; f(a);", "");
    expect_analysis_errors("func f<T>(T x) { x / 0; }\ni32 a = 1;\nf(a);", "3:1 `f<i32>` cannot be used: Division by zero (1:20).\n");
}

//see /docs/language/types/references.md#raw-addresses
TEST(expression_types, raw_addresses) {
    expect_types({
        {"ptr(a)", "ptr(a) : ptr"}, {"ptr(b + 8)", "ptr((+ b 8)) : ptr"}, {"ptr(k)", "ptr(k) : ptr"}, {"ptr(u64(d))", "ptr(u64(d)) : ptr"},
        {"k :== ptr(a)", "(:== k ptr(a)) : bool"}, {"ptr(a) !== r", "(!== ptr(a) r) : bool"}, {"ptr(a) :== ptr(b)", "(:== ptr(a) ptr(b)) : bool"},
        {"ptr(a) :== null", "(:== ptr(a) null) : bool"}, {"null !== ptr(a)", "(!== null ptr(a)) : bool"}, {"a :== ptr(a)", "(:== a ptr(a)) : bool"},
        {"!ptr(a)", "(! bool(ptr(a))) : bool"}, {"t && ptr(a)", "(&& t bool(ptr(a))) : bool"}, {"bool(ptr(a))", "bool(ptr(a)) : bool"}
    });
    expect_error_in_each_expression(address_without_type, {"ptr(a) + 1", "1 + ptr(a)", "-ptr(a)", "~ptr(a)", "ptr(a) == a", "ptr(a) < ptr(b)", "ptr(a) == ptr(b)", "ptr(a) == null", "null != ptr(a)", "ptr(a).x", "ptr(a)[0]", "i32(ptr(a))", "string(ptr(a))", "ptr(ptr(a))", "s + ptr(a)"});
    expect_error_in_each_expression(cannot_convert_explicitly("f32", "ptr"), {"ptr(f)"});
    expect_error_in_each_expression(cannot_convert_explicitly("f64", "ptr"), {"ptr(1.5)"});
    expect_error_in_each_expression(cannot_convert_explicitly("bool", "ptr"), {"ptr(t)", "ptr(true)"});
    expect_error_in_each_expression(cannot_convert_explicitly("point", "ptr"), {"ptr(p)", "ptr(r)"});
    expect_error_in_each_expression(cannot_derive("T"), {"show(ptr(a))"});
}

TEST(expression_types, explicit_conversions_in_statements) {
    for (const auto &[statement, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"a = i32(b);", "(= a i32(b))"}, {"i32 x = i32(b) + 1;", "(define x (= x (+ i32(b) 1)))"}, {"if (bool(a)) { i32(b); }", "(if bool(a) {i32(b)})"}, {"n[u8(a)] = i32(b);", "(= (at n u8(a)) i32(b))"}
    }) {
        SCOPED_TRACE(statement);
        parsed_source source(shade::cstring((std::string("func f(i32 a, i64 b, i32[] n) { ") + statement + " }").c_str()));
        EXPECT_EQ(source.describe_errors(), "");
        EXPECT_EQ(describe_function(source.get_function("f")), expected);
    }

    const std::string invalid_target = "1:17 Only a variable, field or element can be assigned to, or the type of the declaration is unknown.\n";

    for (const std::string_view statement : {"i32(a) = 5;", "ptr(a) = 5;", "i32() = 5;"}) {
        SCOPED_TRACE(statement);
        EXPECT_EQ(parsed_source(shade::cstring((std::string("func f(i32 a) { ") + statement + " }").c_str())).describe_errors(), invalid_target);
    }
}

//see /docs/compiler/type-checker.md#generic-code
TEST(expression_types, explicit_conversions_in_generic_code) {
    for (const auto &[expression, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"i32(g)", "i32(g) : i32"}, {"ptr(g)", "ptr(g) : ptr"}, {"string(g) + s", "(+ string(g) s) : string"}, {"i32(h)", "<error> A value of the type `T[]` cannot be converted to `i32`."}
    }) {
        SCOPED_TRACE(expression);
        EXPECT_EQ(describe("func f<T>(T g, T[] h, string s)", expression), expected);
    }

    parsed_source source("struct point { }\nfunc f<T>(T x) { i32(x); }\nfunc g(point p, f64 d) { f(d); f(p); }");
    EXPECT_EQ(source.describe_errors(), "3:32 `f<point>` cannot be used: A value of the type `point` cannot be converted to `i32` (2:22).\n");
    EXPECT_EQ(describe_function(source.get_function("f<f64>")), "i32(x)");
}

//see /docs/language/variables.md#zero-value
TEST(expression_types, zero_values) {
    expect_types({
        {"i32()", "i32() : i32"}, {"u8()", "u8() : u8"}, {"f64()", "f64() : f64"}, {"bool()", "bool() : bool"}, {"string()", "string() : string"}, {"point()", "point() : point"},
        {"list<i32>()", "list<i32>() : list<i32>"}, {"pair<string, i32[]>().second", "pair<string, i32[]>().second : i32[]"}, {"point().x + a", "(+ point().x a) : i32"},
        {"i32() + b", "(+ i64(i32()) b) : i64"}, {"-i32()", "(- i32()) : i32"}, {"string() == null", "(== string() null) : bool"}, {"a == i32()", "(== a i32()) : bool"}, {"u8(i32())", "u8(i32()) : u8"},
        {"max(i32(), a)", "max[i32() a] : i32"}, {"show(point())", "show[point()] : point"}, {"n[i32()]", "(at n i32()) : i32"}, {"list<i32>().map(text)", "list<i32>().map[text] : string[]"}
    });
    //it is not a literal, so it does not take another type
    expect_error_in_each_expression(no_common_type("i32", "u32"), {"i32() + c"});
    expect_error_in_each_expression(cannot_be_null("i32"), {"i32() == null"});
    expect_error_in_each_expression("The type `point` has no constructor, so it cannot be created from values between parentheses.", {"point(1)", "point(a, b)"});
    expect_error_in_each_expression("The type `list<i32>` has no constructor, so it cannot be created from values between parentheses.", {"list<i32>(a)"});
    expect_error_in_each_expression("Could not parse expression. Unknown token found.", {"missing()", "missing<i32>()"});
    expect_error_in_each_expression("This value is not a function, so it cannot be called.", {"point()(1)"});
    EXPECT_EQ(describe("func f()", "list()").substr(0, 7), "<error>");
    EXPECT_EQ(describe("func f()", "list<i32, i32>()").substr(0, 7), "<error>");
}

TEST(expression_types, zero_values_in_modules) {
    parsed_source source("module m { struct point { } module n { func f() { point(); m::point(); ::m::point(); } } } func g(i32 a) { m::point(); a = i32(); m::point p = m::point(); }");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("m::n::f")), "m::point() m::point() m::point()");
    EXPECT_EQ(describe_function(source.get_function("g")), "m::point() (= a i32()) (define p (= p m::point()))");
}

//the nearest struct or function is used, see /docs/language/modules.md#name-lookup
TEST(expression_types, nearest_struct_or_function) {
    for (const auto &[source_text, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"func point() { } module m { struct point { } func f() { point(); } }", "m::point()"},
        {"func point() { } module m { struct point { } module n { func f() { point(); } } }", "m::point()"},
        {"module n { func point() { } } module m { module n { struct point { } } func f() { n::point(); } }", "m::n::point()"},
        {"func box<T>() { } module m { struct box<T> { } func f() { box<i32>(); } }", "m::box<i32>()"},
        {"struct point { } module m { func point() { } func f() { point(); } }", "point[]"},
        {"struct point { } module m { func point() { } module n { func f() { point(); } } }", "point[]"},
        {"func point() { } module m { struct point { } func f() { ::point(); } }", "point[]"},
        {"func point() { } module m { struct other { } func f() { point(); } }", "point[]"}
    }) {
        SCOPED_TRACE(source_text);
        parsed_source source(source_text);
        EXPECT_EQ(source.describe_errors(), "");
        const auto *function = source.get_function("m::f") != nullptr ? source.get_function("m::f") : source.get_function("m::n::f");
        ASSERT_NE(function, nullptr);
        EXPECT_EQ(describe_function(function), expected);
    }

    //a method is nearer than everything in a module
    parsed_source source("struct point { } struct c { func point() { } func f() { point(); } }");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("c::f")), "point[]");
}

//a function that is used as a value is found in the same way as one that is called
TEST(expression_types, nearest_struct_or_function_as_value) {
    const std::string apply = "func apply(ref func() f) { } ";

    for (const auto &[source_text, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"struct point { } module m { func point() { } func f() { apply(point); } }", "apply[point]"},
        {"func point() { } module m { struct point { } func f() { apply(::point); } }", "apply[point]"},
        {"func point() { } module m { struct other { } func f() { apply(point); } }", "apply[point]"}
    }) {
        SCOPED_TRACE(source_text);
        parsed_source source(shade::cstring((apply + source_text).c_str()));
        EXPECT_EQ(source.describe_errors(), "");
        EXPECT_EQ(describe_function(source.get_function("m::f")), expected);
    }

    //the nearest one is a struct, which is not a value
    for (const std::string source_text : {
        "func point() { } module m { struct point { } func f() { apply(point); } }",
        "func point() { } module m { struct point { } module n { func f() { apply(point); } } }",
        "module n { func point() { } } module m { module n { struct point { } } func f() { apply(n::point); } }"
    }) {
        SCOPED_TRACE(source_text);
        const std::string complete_source = apply + source_text;
        const auto column = complete_source.rfind("apply(") + std::string("apply(").size() + 1;
        EXPECT_EQ(parsed_source(shade::cstring(complete_source.c_str())).describe_errors(), "1:" + std::to_string(column) + " Could not parse expression. Unknown token found.\n");
    }
}

//see /docs/language/generics/using-parameters.md#what-a-generic-parameter-supports
TEST(expression_types, zero_values_in_generic_code) {
    for (const auto &[expression, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"T()", "T() : T"}, {"T() == g", "(== T() g) : <unknown>"}, {"T().x", "T().x : <unknown>"}, {"list<T>()", "list<T>() : list<T>"}, {"max(T(), g)", "max[T() g] : <unknown>"},
        {"T(5)", "T[5] : T"}, {"T(5) == g", "(== T[5] g) : <unknown>"}
    }) {
        SCOPED_TRACE(expression);
        EXPECT_EQ(describe("func f<T>(T g)", expression), expected);
    }

    parsed_source source(R"(
        struct point { i32 x; }
        struct box<T> { T value; func reset() { value = T(); } }
        func T() { }
        func make<T>() -> T { return T(); }
        func g(box<string> b) { make<i32>(); make<point>(); make<ref point>(); make<i32[]>(); make<i32[3]>(); make<box<i32>>(); b.reset(); }
    )");
    EXPECT_EQ(source.describe_errors(), "");

    for (const std::string type : {"i32", "point", "ref point", "i32[]", "i32[3]", "box<i32>"}) {
        SCOPED_TRACE(type);
        EXPECT_EQ(describe_function(source.get_function(("make<" + type + ">").c_str())), "(return " + type + "())");
    }

    EXPECT_EQ(describe_function(source.get_function("box<string>::reset")), "(= value string())");
}
