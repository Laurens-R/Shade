//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/ast/ast_node.hpp>
#include <compiler/meta/function_definition.hpp>
#include <compiler/meta/type_expression.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

static constexpr const char * definitions = R"(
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

static constexpr const char * parameters =
    "i32 a, i64 b, u8 u, u32 c, f32 f, f64 d, bool t, string s, point p, ref point r, ref i32 q, ref i32 z, ptr i32 k, i32[] n, i32[3] v, const i32 e, list<i32> l, pair<string, i32> x, pair<string, i64> y, ref i32[] w, ref func(i32) -> string h";

/// The AST and the type of an expression, such as `(+ i64(a) b) : i64`.
static std::string describe(const std::string & function, const std::string & expression) {
    parsed_source source(shade::cstring((std::string(definitions) + function + " { " + expression + "; }").c_str()));
    if (!source.context.get_errors().empty()) {
        EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
        return "<error> " + std::string(source.context.get_errors().front().message.to_c_string());
    }

    const auto & node = source.get_function("f")->ast->at(0);
    return describe_node(node) + " : " + (node.related_type_expression == nullptr ? "<unknown>" : describe_type(*node.related_type_expression));
}

static void expect_types(const std::vector<std::pair<const char *, const char *>> & expressions) {
    for (const auto & [expression, expected] : expressions) {
        SCOPED_TRACE(expression);
        EXPECT_EQ(describe(std::string("func f(") + parameters + ")", expression), expected);
    }
}

/// Every expression must give one error, with exactly this message.
static void expect_errors(const std::string & message, const std::vector<const char *> & expressions) {
    for (const auto * expression : expressions) {
        SCOPED_TRACE(expression);
        EXPECT_EQ(describe(std::string("func f(") + parameters + ")", expression), "<error> " + message);
    }
}

static std::string cannot_use(const std::string & type) { return "This operator cannot be used with the type `" + type + "`."; }
static std::string cannot_convert(const std::string & from, const std::string & to) { return "A value of the type `" + from + "` cannot be converted to `" + to + "` automatically."; }
static std::string no_common_type(const std::string & first, const std::string & second) { return "`" + first + "` and `" + second + "` cannot be converted to the same type."; }
static std::string does_not_fit(const std::string & type) { return "This number does not fit in the type `" + type + "`."; }
static std::string result_does_not_fit(const std::string & type) { return "The result of this calculation does not fit in the type `" + type + "`."; }
static std::string cannot_be_null(const std::string & type) { return "A value of the type `" + type + "` cannot be null."; }
static std::string cannot_derive(const std::string & parameter) { return "The generic argument `" + parameter + "` cannot be derived from this call."; }
static constexpr const char * null_without_type = "`null` has no type here, because nothing around it determines one.";
static constexpr const char * no_value = "This function does not return a value, so its result cannot be used.";

//see /docs/language/expressions.md#operands-of-different-types
TEST(expression_types, operands_of_different_types) {
    expect_types({
        {"a + b", "(+ i64(a) b) : i64"}, {"b - a", "(- b i64(a)) : i64"}, {"a * f", "(* f32(a) f) : f32"}, {"f / d", "(/ f64(f) d) : f64"}, {"a + q", "(+ a q) : i32"},
        {"b + t", "(+ b i64(t)) : i64"}, {"b == t", "(== b i64(t)) : bool"}, {"t == t", "(== t t) : bool"}, {"a < b", "(< i64(a) b) : bool"}, {"u & a", "(& i32(u) a) : i32"}
    });
    expect_errors(no_common_type("i32", "u32"), {"a + c", "a == c"});
    expect_errors(cannot_use("bool"), {"t + t"});
    expect_errors(cannot_use("f32"), {"f & a", "f | f"});
}

//see /docs/language/expressions.md#bitwise-operators
TEST(expression_types, shifts) {
    expect_types({{"a << b", "(<< a b) : i32"}, {"u >> c", "(>> u c) : u8"}, {"a << 3", "(<< a 3) : i32"}});
    expect_errors(cannot_use("f32"), {"f << a", "a >> f"});
}

//see /docs/language/expressions.md#bitwise-operators
TEST(expression_types, bitwise_operators_with_a_bool) {
    expect_types({
        {"a & t", "(& a i32(t)) : i32"}, {"t | b", "(| i64(t) b) : i64"}, {"u ^ t", "(^ u u8(t)) : u8"},
        {"a << t", "(<< a i32(t)) : i32"}, {"t << a", "(<< i32(t) a) : i32"}, {"t >> b", "(>> i64(t) b) : i64"}, {"t << q", "(<< i32(t) q) : i32"}, {"t << 3", "(<< i64(t) 3) : i64"}
    });
    expect_errors(cannot_use("bool"), {"t & t", "t | t", "t ^ t", "t << t", "t >> t", "~t"});
    expect_errors(cannot_use("f32"), {"t & f", "f | t", "t << f", "f >> t"});
}

//see /docs/language/types/conversions.md#types-of-literals
TEST(expression_types, literals) {
    expect_types({
        {"a * 2", "(* a 2) : i32"}, {"1 + u", "(+ 1 u) : u8"}, {"u + (200 + 55)", "(+ u (+ 200 55)) : u8"}, {"f + 1.5", "(+ f 1.5) : f32"}, {"d + 1", "(+ d 1) : f64"}, {"a + -1", "(+ a (- 1)) : i32"},
        {"1 + 2", "(+ 1 2) : i64"}, {"1.5 + 2", "(+ 1.5 2) : f64"}, {"u + 'b'", "(+ u 98) : u8"}
    });
    expect_errors(does_not_fit("u8"), {"u + 300"});
    expect_errors(result_does_not_fit("u8"), {"u + (255 + 1)"});
    expect_errors(result_does_not_fit("u32"), {"c + -1"});

    parsed_source source("func f(u8 u) { u + (200 + 55); }");
    const auto & calculation = source.get_function("f")->ast->at(0).get_child_node(1);
    for (const auto * node : std::vector<const shade::ast_node *>{&calculation, &calculation.get_child_node(0), &calculation.get_child_node(1)}) {
        EXPECT_EQ(describe_type(*node->related_type_expression), "u8");
    }
}

//the literals get the type before the calculation, so `1 / 2` is 0.5 for an f64 and 0 for an i32
TEST(expression_types, calculation_with_only_literals) {
    for (const auto * type : {"f64", "f32", "i32"}) {
        SCOPED_TRACE(type);
        parsed_source source(shade::cstring((std::string("func f(") + type + " x) { x * (1 / 2); }").c_str()));
        ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

        const auto & node = source.get_function("f")->ast->at(0);
        EXPECT_EQ(describe_node(node), "(* x (/ 1 2))");
        const auto & division = node.get_child_node(1);
        for (const auto * part : std::vector<const shade::ast_node *>{&node, &division, &division.get_child_node(0), &division.get_child_node(1)}) {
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
    expect_errors(cannot_use("string"), {"s - s", "s * 2"});

    //a character literal is joined as the character, so it is not a number that is converted
    parsed_source source("func f() { \"a\" + 'b'; }");
    const auto & character = source.get_function("f")->ast->at(0).get_child_node(1);
    EXPECT_EQ(character.type, shade::ast_node_types::constant_value);
    EXPECT_EQ(describe_type(*character.related_type_expression), "string");
}

//see /docs/language/expressions.md#arithmetic-operators
TEST(expression_types, unary_operators) {
    expect_types({{"-a", "(- a) : i32"}, {"-d", "(- d) : f64"}, {"-q", "(- q) : i32"}, {"~u", "(~ u) : u8"}});
    expect_errors(cannot_use("u32"), {"-c"});
    expect_errors(cannot_use("bool"), {"-t"});
    expect_errors(cannot_use("string"), {"-s"});
    expect_errors(cannot_use("f32"), {"~f"});
}

//see /docs/language/expressions.md#logical-operators
TEST(expression_types, logical_operators) {
    expect_types({
        {"a && t", "(&& bool(a) t) : bool"}, {"r || k", "(|| bool(r) bool(k)) : bool"}, {"!s", "(! bool(s)) : bool"}, {"!n", "(! bool(n)) : bool"}, {"!d", "(! bool(d)) : bool"}
    });
    expect_errors(cannot_convert("point", "bool"), {"!p", "t && p"});
    expect_errors(null_without_type, {"!null"});
}

//see /docs/language/expressions.md#arithmetic-operators
TEST(expression_types, struct_is_not_an_arithmetic_operand) {
    expect_types({{"p.x + 1", "(+ p.x 1) : i32"}, {"r.x + 1", "(+ r.x 1) : i32"}});
    expect_errors(cannot_use("point"), {"p + 1", "1 + p", "p + p", "r + 1", "p - 1", "p * 2", "p / 2", "p % 2", "s + p"});
}

//see /docs/language/structs.md#comparing
TEST(expression_types, structs_cannot_be_compared) {
    expect_errors(cannot_use("point"), {"p == p", "p != p"});
}

//see /docs/language/expressions.md#comparison-operators
TEST(expression_types, arrays_and_functions_cannot_be_compared) {
    expect_errors(cannot_use("i32[]"), {"n == n", "n != n", "n < n", "n == w", "n == 1"});
    expect_errors(cannot_use("ref i32[]"), {"w == w", "w == n"});
    expect_errors(cannot_use("i32[3]"), {"v == v", "v >= v"});
    expect_errors(cannot_use("ref func(i32) -> string"), {"h == h", "h != text", "text == text", "h > h"});
    expect_types({
        {"n[0] == v[0]", "(== (at n 0) (at v 0)) : bool"}, {"w == null", "(== w null) : bool"}, {"null != h", "(!= null h) : bool"}, {"w :== w", "(:== w w) : bool"}, {"h :== h", "(:== h h) : bool"}
    });
}

//see /docs/language/expressions.md#arithmetic-operators and /docs/language/expressions.md#bitwise-operators
TEST(expression_types, arrays_and_structs_in_a_calculation) {
    expect_errors(cannot_use("i32[]"), {"n + 1", "1 + n", "n + n", "w - 1", "n * 2", "n / 2", "n % 2", "s + n", "-n", "n & 1", "1 | n", "w ^ 1", "~n", "~w", "n << 1", "1 >> n"});
    expect_errors(cannot_use("i32[3]"), {"v + v", "v & v"});
    expect_errors(cannot_use("point"), {"p & 1", "1 | p", "p ^ p", "r & 1", "~p", "~r", "p << 1", "1 >> p"});
    expect_types({{"n[0] + 1", "(+ (at n 0) 1) : i32"}, {"p.x & 1", "(& p.x 1) : i32"}});
}

//see /docs/language/types/references.md#null
TEST(expression_types, comparison_with_null) {
    expect_types({
        {"r == null", "(== r null) : bool"}, {"null != r", "(!= null r) : bool"}, {"q == null", "(== q null) : bool"}, {"k != null", "(!= k null) : bool"}, {"s == null", "(== s null) : bool"}, {"n == null", "(== n null) : bool"}
    });
    expect_errors(cannot_be_null("i32"), {"a == null", "null != a"});
    expect_errors(cannot_be_null("f64"), {"d == null"});
    expect_errors(cannot_be_null("bool"), {"t != null"});
    expect_errors(cannot_be_null("point"), {"p == null"});
    expect_errors(cannot_be_null("i32[3]"), {"v == null"});
    expect_errors(cannot_be_null("i64"), {"5 == null"});
    expect_errors(null_without_type, {"null == null"});
}

//see /docs/language/types/references.md#comparing-references
TEST(expression_types, reference_comparison) {
    expect_types({{"q :== z", "(:== q z) : bool"}, {"q !== z", "(!== q z) : bool"}, {"q :== k", "(:== q k) : bool"}});
    expect_errors(cannot_use("i32"), {"a :== a", "a !== a", "q :== a", "a :== q"});
    expect_errors(cannot_use("string"), {"s :== s"});
    expect_errors(cannot_use("point"), {"p :== p"});
    expect_errors(no_common_type("i32", "point"), {"q :== r"});
    //`null` is not a `ref` or `ptr`: whether a reference refers to nothing is asked with `==`
    expect_errors(null_without_type, {"q :== null", "null :== q", "k !== null", "null :== null"});
}

//see /docs/language/functions.md#return-type
TEST(expression_types, function_without_a_value) {
    expect_types({{"nothing()", "nothing[] : <void>"}});
    expect_errors(no_value, {"nothing() + 1", "!nothing()", "nothing() == null"});
}

//see /docs/language/generics/calls.md#calling-a-generic-function
TEST(expression_types, derived_generic_arguments) {
    expect_types({
        {"max(1, 2)", "max[1 2] : i64"}, {"max(a, b)", "max[a b] : i64"}, {"max(a, 2)", "max[a 2] : i32"}, {"show(r)", "show[r] : point"}, {"show(e)", "show[e] : i32"},
        {"first(n)", "first[n] : i32"}, {"add(n, 5)", "add[n 5] : i32"}, {"add(n, d)", "add[n d] : i32"}, {"same(s, null)", "same[s null] : string"}, {"same(null, s)", "same[null s] : string"},
        {"swap(q, z)", "swap[q z] : ref i32"}, {"swap(e, e)", "swap[e e] : const ref i32"}, {"map(n, text)", "map[n text] : string[]"}, {"get_first(x)", "get_first[x] : string"},
        {"max(a, b) + 1", "(+ max[a b] 1) : i64"}, {"max(p, p).x", "max[p p].x : i32"}
    });
    expect_errors(no_common_type("i32", "u32"), {"max(a, c)"});
    expect_errors(no_common_type("point", "i32"), {"max(p, a)"});
    expect_errors(cannot_convert("i64", "i32"), {"add(n, b)"});
    expect_errors(cannot_convert("f64", "i32"), {"add(n, 2.5)"});
    expect_errors("A generic argument cannot be both `i32` and `i64`.", {"map(n, wide)", "swap(q, b)"});
    expect_errors(cannot_convert("i32", "T[]"), {"first(a)"});
    expect_errors(cannot_convert("i64", "i32"), {"get_first(y)"});
    expect_errors(cannot_derive("T"), {"show(null)", "empty()"});
    expect_errors(cannot_derive("To"), {"convert(d)"});
}

TEST(expression_types, derived_generic_arguments_of_methods) {
    expect_types({{"l.map(text)", "l.map[text] : string[]"}, {"l.pick(s)", "l.pick[s] : i32"}, {"l.map(text)[0]", "(at l.map[text] 0) : string"}});
    expect_errors(cannot_convert("i64", "i32"), {"l.map(wide)"});
    expect_errors(cannot_derive("U"), {"l.pick(null)"});
}

//see /docs/compiler/type-checker.md#generic-code
TEST(expression_types, generic_code) {
    for (const auto & [expression, expected] : std::vector<std::pair<const char *, const char *>>{
        {"g + 1", "(+ g 1) : <unknown>"}, {"-g", "(- g) : <unknown>"}, {"g + 1 + a", "(+ (+ g 1) a) : <unknown>"}, {"g == g", "(== g g) : bool"}, {"g == null", "(== g null) : bool"}, {"!g", "(! g) : bool"},
        {"g && a", "(&& g bool(a)) : bool"}, {"max(g, a)", "max[g a] : <unknown>"}, {"first(h)", "first[h] : T"}, {"count(g)", "count[g] : i32"},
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
