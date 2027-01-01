//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#include <cstddef>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/lexer/language_token.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/module_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <compiler/frontend/parser/parser.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

namespace {
    constexpr std::string_view unknown_token = "Could not parse expression. Unknown token found.";
    constexpr std::string_view no_value = "This function does not return a value, so its result cannot be used.";
    constexpr std::string_view without_owner = "An object that is created with `new` needs an owner, so it can only go to an `owned ref`, with `:=` or `<-`.";
    constexpr std::string_view unknown_list = "The struct of this list is not known here. Write its name before the `{`.";
    constexpr std::string_view unknown_null = "`null` has no type here, because nothing around it determines one.";
    constexpr std::string_view declarations = "struct point { i32 x = 1; i32 y = 5; } struct node { i32 v; constructor(i32 v) { } } func nothing() { } func make() -> owned ref node { return new node(1); } func twice(i32 v) -> i32 { return v; } func triple(i32 v) -> i32 { return v; }";
    constexpr std::string_view parameters = "(bool c, i32 a, i32 b, i64 l, u32 u, f32 d, string s, point p, point q, ref point r, ref point t, const ref point k, ptr point w, i32[] items, ref i32 n, ref string z)";

    /// The statements of `f`, or all errors. The body is on line 3.
    std::string describe(const std::string_view body, const std::string_view signature = parameters) {
        parsed_source source(shade::cstring((std::string(declarations) + "\nfunc f" + std::string(signature) + " {\n" + std::string(body) + " }").c_str()));
        return source.context.get_errors().empty() ? describe_function(source.get_function("f")) : source.describe_errors();
    }

    /// The type of the last statement in the body, or all errors.
    std::string describe_result_type(const std::string_view body, const std::string_view signature = parameters) {
        parsed_source source(shade::cstring((std::string(declarations) + "\nfunc f" + std::string(signature) + " {\n" + std::string(body) + " }").c_str()));
        return source.context.get_errors().empty() ? describe_type_of(source.get_function("f")->ast->back()) : source.describe_errors();
    }

    std::string error(const std::string_view position, const std::string_view message) {
        return std::string(position) + " " + std::string(message) + "\n";
    }

    std::string no_common_type(const std::string_view position, const std::string_view first, const std::string_view second) {
        return error(position, "`" + std::string(first) + "` and `" + std::string(second) + "` cannot be converted to the same type.");
    }
}

//see /docs/language/expressions.md#conditional-expression
TEST(conditional_expressions, nodes) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"c ? a : b;", "(? c a b)"},
        //everything around it belongs to the condition or the last branch
        {"a > b ? a : b;", "(? (> a b) a b)"},
        {"a + 1 > b || c ? a + 1 : b * 2;", "(? (|| (> (+ a 1) b) c) (+ a 1) (* b 2))"},
        {"(c ? a : b) + 1;", "(+ (? c a b) 1)"},
        {"1 + (c ? a : b);", "(+ 1 (? c a b))"},
        {"!c ? -a : -1;", "(? (! c) (- a) (- 1))"},
        //right associative, also in the first branch
        {"c ? a : !c ? b : 5;", "(? c a (? (! c) b 5))"},
        {"c ? !c ? a : b : 5;", "(? c (? (! c) a b) 5)"},
        {"c ? !c ? a : b : c ? b : a;", "(? c (? (! c) a b) (? c b a))"},
        //brackets
        {"c ? (!c ? a : b) : 5;", "(? c (? (! c) a b) 5)"},
        {"(c) ? (a) : (b);", "(? c a b)"},
        {"twice(c ? a : b);", "twice[(? c a b)]"},
        {"items[c ? a : b];", "(at items (? c a b))"},
        {"i32[c ? a : b];", "(new owned i32[] (? c a b))"},
        {"lengthof(c ? items : items);", "(lengthof (? c items items))"},
        {"(c ? p : q).x;", "(? c p q).x"},
        {"(c ? twice : triple)(5);", "(call (? c twice triple) 5)"},
        //in statements
        {"i32 x = c ? a : b;", "(define x (= x (? c a b)))"},
        {"a = c ? a : b;", "(= a (? c a b))"},
        {"a += c ? a : b;", "(+= a (? c a b))"},
        {"if (c ? c : !c) { }", "(if (? c c (! c)) {})"},
        {"owned i32[] x := { c ? a : b, 5 };", "(define x (:= x owned i32[]{(? c a b) 5}))"},
        {"point x = { x = c ? a : b };", "(define x (= x point{(= x (? c a b))}))"},
        {"foreach (i32 x in c ? items : items) { }", "(foreach (define x) (? c items items) {})"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(body), expected);
    }

    parsed_source source("func f(bool c, i32 a) -> i32 { return c ? a : ::b; } i32 b = 1; i32 d = b > 1 ? b : 2;");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("f")), "(return (? c a b))");
    EXPECT_EQ(describe_module(source.get_module("")), "(define b (= b 1)) (define d (= d (? (> b 1) b 2)))");

    const auto &value = source.get_function("f")->ast->at(0).get_child_node(1);
    EXPECT_EQ(value.type, shade::ast_node_types::conditional_expression);
    EXPECT_EQ(value.get_argument_node_count(), 3);
    EXPECT_EQ(value.get_child_node_count(), 0);
}

//the condition follows the rules of an operand of `!`
TEST(conditional_expressions, conditions) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"a ? a : b;", "(? bool(a) a b)"},
        {"s ? a : b;", "(? bool(s) a b)"},
        {"items ? a : b;", "(? bool(items) a b)"},
        {"p ? a : b;", error("3:1", "A value of the type `point` cannot be converted to `bool` automatically.")},
        {"null ? a : b;", error("3:1", unknown_null)},
        {"nothing() ? a : b;", error("3:1", no_value)},
        {"a = { } ? a : b;", error("3:5", unknown_list)}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(body), expected);
    }
}

//the condition of a statement follows the same rules
TEST(conditional_expressions, conditions_of_statements) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"if (a) { }", "(if bool(a) {})"},
        {"if (c) { } else if (d) { }", "(if c {}) (else-if bool(d) {})"},
        {"if (s) { }", "(if bool(s) {})"},
        {"if (items) { }", "(if bool(items) {})"},
        {"while (a) { }", "(while bool(a) {})"},
        {"for (a = 0; a; a++) { }", "(for (= a 0) bool(a) (a ++) {})"},
        {"if (p) { }", error("3:5", "A value of the type `point` cannot be converted to `bool` automatically.")},
        {"while (p) { }", error("3:8", "A value of the type `point` cannot be converted to `bool` automatically.")},
        {"for (a = 0; p; a++) { }", error("3:13", "A value of the type `point` cannot be converted to `bool` automatically.")},
        {"if (nothing()) { }", error("3:5", no_value)}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(body), expected);
    }
}

TEST(conditional_expressions, values) {
    for (const auto &[body, nodes, type] : std::vector<std::tuple<std::string_view, std::string_view, std::string_view>>{
        {"c ? a : b;", "(? c a b)", "i32"},
        {"c ? a : l;", "(? c i64(a) l)", "i64"},
        {"c ? l : a;", "(? c l i64(a))", "i64"},
        {"c ? a : d;", "(? c f32(a) d)", "f32"},
        {"c ? a : c;", "(? c a i32(c))", "i32"},
        {"c ? c : !c;", "(? c c (! c))", "bool"},
        {"c ? s : a;", "(? c s string(a))", "string"},
        {"c ? c : s;", "(? c string(c) s)", "string"},
        {"c ? p : q;", "(? c p q)", "point"},
        {"c ? items : items;", "(? c items items)", "i32[]"},
        {"c ? point() : p;", "(? c point() p)", "point"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(body), nodes);
        EXPECT_EQ(describe_result_type(body), type);
    }

    //two arrays without an owner in common give an array without one
    for (const auto &[body, type] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"c ? n : w;", "i32[]"}, {"c ? w : n;", "i32[]"}, {"c ? w : w;", "owned i32[]"}, {"c ? n : k;", "const i32[]"}, {"c ? k : w;", "const i32[]"}, {"c ? w : null;", "owned i32[]"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe_result_type(body, "(bool c, i32[] n, owned i32[] w, const i32[] k)"), type);
    }

    EXPECT_EQ(describe("c ? l : 5 > u;"), "(? c l i64((> 5 u)))");
    EXPECT_EQ(describe("c ? a : u;"), no_common_type("3:3", "i32", "u32"));
    EXPECT_EQ(describe("c ? p : a;"), no_common_type("3:3", "point", "i32"));
    EXPECT_EQ(describe("c ? s : p;"), no_common_type("3:3", "string", "point"));
    EXPECT_EQ(describe("c ? p : s;"), no_common_type("3:3", "point", "string"));
    EXPECT_EQ(describe("c ? p : make();"), no_common_type("3:3", "point", "node"));
    EXPECT_EQ(describe("c ? items : a;"), no_common_type("3:3", "i32[]", "i32"));
    EXPECT_EQ(describe("c ? p : 5;"), no_common_type("3:3", "point", "i64"));
    EXPECT_EQ(describe("c ? l : x;", "(bool c, i64 l, u64 x)"), no_common_type("3:3", "i64", "u64"));
}

//the same kind of reference to the same type stays a reference (Q192)
TEST(conditional_expressions, references) {
    for (const auto &[body, type] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"c ? r : t;", "ref point"},
        {"c ? r : k;", "const ref point"},
        {"c ? k : r;", "const ref point"},
        {"c ? w : w;", "ptr point"},
        {"c ? r : null;", "ref point"},
        {"c ? null : w;", "ptr point"},
        {"c ? z : null;", "ref string"},
        {"c ? make() : make();", "owned ref node"},
        {"c ? ptr(8) : ptr(16);", "ptr"},
        {"c ? twice : triple;", "ref func(i32) -> i32"},
        {"c ? twice : null;", "ref func(i32) -> i32"},
        //every other combination is a value
        {"c ? r : p;", "point"},
        {"c ? p : k;", "point"},
        {"c ? r : w;", "point"},
        {"c ? n : a;", "i32"},
        {"c ? n : l;", "i64"},
        {"c ? z : s;", "string"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe_result_type(body), type);
    }

    EXPECT_EQ(describe("ref point x := c ? r : t;"), "(define x (:= x (? c r t)))");
    EXPECT_EQ(describe("r := c ? t : null;"), "(:= r (? c t null))");
    EXPECT_EQ(describe("var x := c ? r : t; x.x = 1;"), "(define x (:= x (? c r t))) (= x.x 1)");
    EXPECT_EQ(describe("(c ? r : t) :== r;"), "(:== (? c r t) r)");
    EXPECT_EQ(describe("(c ? a : b) :== n;"), error("3:4", "This value has no address, because it is not stored anywhere. Only a variable, field, element or reference can be compared with `:==` and `!==`."));
    EXPECT_EQ(describe("c ? ptr(8) : a;"), error("3:5", "The type of the value at this address is not known. Assign the address to a `ptr` first."));

    //a temporary value cannot be changed through a reference when choosing between functions
    const std::string_view functions = "func g(ref point v) { } func g(i32 v, i32 w) { } struct point { i32 x; }\n";
    expect_errors(std::string(functions) + "func f(bool c, ref point r, point p) { g(c ? r : r); }", "");
    expect_errors(std::string(functions) + "func f(bool c, ref point r, point p) { g(c ? r : p); }", "2:40 None of the functions with this name accepts these arguments.\n");
    expect_errors(std::string(functions) + "func f(bool c, const ref point r) { g(c ? r : null); }", "2:37 None of the functions with this name accepts these arguments.\n");
}

//a branch without a type gets it from the other one, or else from the place where the result is used (Q191)
TEST(conditional_expressions, null_branches) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"string x = c ? s : null;", "(define x (= x (? c s null)))"},
        {"string x = c ? null : \"a\";", "(define x (= x (? c null \"a\")))"},
        {"string x = c ? null : null;", "(define x (= x (? c null null)))"},
        {"ref point x := c ? null : null;", "(define x (:= x (? c null null)))"},
        {"i32[] x := c ? items : null;", "(define x (:= x (? c items null)))"},
        {"var x = c ? null : s;", "(define x (= x (? c null s)))"},
        {"s == (c ? null : null);", "(== s (? c null null))"},
        {"var x = c ? null : null;", error("3:11", unknown_null)},
        {"c ? a : null;", error("3:5", "A value of the type `i32` cannot be null.")},
        {"c ? null : 5;", error("3:12", "A value of the type `i64` cannot be null.")},
        {"c ? p : null;", error("3:5", "A value of the type `point` cannot be null.")},
        {"(c ? null : null).x;", error("3:18", "This value has no members. Only structs have them.")},
        {"(c ? null : null) == null;", error("3:4", unknown_null)},
        {"(c ? null : null) + 1;", error("3:4", unknown_null)},
        {"lengthof(c ? null : null);", error("3:10", "`lengthof` can only be used for an array or a string.")},
        {"foreach (i32 x in c ? null : null) { }", error("3:19", "A `foreach` can only go through the elements of an array or the characters of a string.")}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(body), expected);
    }
}

TEST(conditional_expressions, literal_branches) {
    for (const auto &[body, nodes, type] : std::vector<std::tuple<std::string_view, std::string_view, std::string_view>>{
        {"c ? 1 : 2;", "(? c 1 2)", "i64"},
        {"c ? 1 : 2.5;", "(? c 1 2.5)", "f64"},
        {"c ? a : 5;", "(? c a 5)", "i32"},
        {"c ? 5 * 2 : a;", "(? c (* 5 2) a)", "i32"},
        {"c ? d : 5;", "(? c d 5)", "f32"},
        {"c ? 5 : s;", "(? c string(5) s)", "string"},
        {"c ? 'b' : s;", "(? c 98 s)", "string"},
        //the operator next to it determines the type of both literals
        {"a + (c ? 1 : 2);", "(+ a (? c 1 2))", "i32"},
        {"(c ? 1 : c ? 2 : 3) * a;", "(* (? c 1 (? c 2 3)) a)", "i32"},
        {"d * (c ? 1 / 2 : 3);", "(* d (? c (/ 1 2) 3))", "f32"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(body), nodes);
        EXPECT_EQ(describe_result_type(body), type);
    }

    parsed_source source("func f(bool c, u8 a) { a + (c ? 1 : 2 + 3); }");
    ASSERT_EQ(source.describe_errors(), "");
    const auto &value = source.get_function("f")->ast->at(0).get_child_node(1);
    EXPECT_EQ(describe_type_of(value), "u8");
    EXPECT_EQ(describe_type_of(value.get_argument_node(1)), "u8");
    EXPECT_EQ(describe_type_of(value.get_argument_node(2).get_child_node(1)), "u8");

    expect_errors("func f(bool c, u8 a) { a + (c ? 1 : 300); }", "1:37 This number does not fit in the type `u8`.\n");
    expect_errors("func f(bool c, u8 a) { c ? a : 300; }", "1:32 This number does not fit in the type `u8`.\n");
    expect_errors("func f(bool c) { var a = c ? 1 : 0xFFFFFFFFFFFFFFFF; }", "1:34 This number does not fit in the type `i64`.\n");
    expect_errors("func f(bool c) { u8(c ? 1 : 2); }", "");

    //a literal fits in every type that contains both values
    const std::string functions = "func g(u8 v) { } func g(string v) { }\n";
    expect_errors(functions + "func f(bool c) { g(c ? 1 : 2); }", "");
    parsed_source chosen(shade::cstring((functions + "func f(bool c) { g(c ? 1 : 300); }").c_str()));
    EXPECT_EQ(describe_signature(chosen.get_function("f")->ast->at(0).related_function_definition), "(string v)");
}

//see /docs/language/types/conversions.md#types-of-literals
TEST(conditional_expressions, literals_in_a_calculation) {
    for (const auto &[body, nodes, type] : std::vector<std::tuple<std::string_view, std::string_view, std::string_view>>{
        {"(c ? 1 : 2) * 2;", "(* (? c 1 2) 2)", "i64"},
        {"a + (c ? 1 : 2) * 2;", "(+ a (* (? c 1 2) 2))", "i32"},
        {"d * ((c ? 1 : 2) / 4);", "(* d (/ (? c 1 2) 4))", "f32"},
        {"a + -(c ? 1 : 2);", "(+ a (- (? c 1 2)))", "i32"},
        {"a + ((c ? 1 : 2) << b);", "(+ a (<< (? c 1 2) b))", "i32"},
        {"a == (c ? 1 : 2) + 1;", "(== a (+ (? c 1 2) 1))", "bool"},
        //another number next to a branch determines the type
        {"a + (c ? l : 2) * 2;", "(+ i64(a) (* (? c l 2) 2))", "i64"}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(body), nodes);
        EXPECT_EQ(describe_result_type(body), type);
    }

    parsed_source source("func f(bool c, u8 a) { a + (c ? 1 : 2) * 3; }");
    ASSERT_EQ(source.describe_errors(), "");
    const auto &value = source.get_function("f")->ast->at(0).get_child_node(1);
    EXPECT_EQ(describe_type_of(value), "u8");
    EXPECT_EQ(describe_type_of(value.get_child_node(1)), "u8");
    EXPECT_EQ(describe_type_of(value.get_child_node(0)), "u8");
    EXPECT_EQ(describe_type_of(value.get_child_node(0).get_argument_node(1)), "u8");
    EXPECT_EQ(describe_type_of(value.get_child_node(0).get_argument_node(2)), "u8");

    expect_errors("func f(bool c, u8 a) { a + (c ? 1 : 300) * 2; }", "1:37 This number does not fit in the type `u8`.\n");
    expect_errors("func f(bool c) { var a = (c ? 1 : 0xFFFFFFFFFFFFFFFF) * 2; }", "1:35 This number does not fit in the type `i64`.\n");
}

TEST(conditional_expressions, list_branches) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"point x = c ? { x = 1 } : p;", "(define x (= x (? c point{(= x 1)} p)))"},
        {"var x = c ? r : { x = 1 };", "(define x (= x (? c r point{(= x 1)})))"},
        {"point x = c ? { x = 1 } : { };", "(define x (= x (? c point{(= x 1)} point{})))"},
        {"owned i32[] x := c ? { 1, 2 } : { };", "(define x (:= x (? c owned i32[]{1 2} owned i32[]{})))"},
        {"owned i32[] x := c ? { 1 } : null;", "(define x (:= x (? c owned i32[]{1} null)))"},
        {"c ? items : { 1 };", "(? c items i32[]{1})"},
        {"owned i32[][] x := { c ? { 1 } : { 2 }, i32[a] };", "(define x (:= x owned i32[][]{(? c owned i32[]{1} owned i32[]{2}) (new owned i32[] a)}))"},
        {"point x = c ? { } : c ? { x = 1 } : { y = 2 };", "(define x (= x (? c point{} (? c point{(= x 1)} point{(= y 2)}))))"},
        {"point x; x = c ? { } : { x = 1 };", "(define x) (= x (? c point{} point{(= x 1)}))"},
        {"foreach (i32 x in c ? { 1 } : { 2 }) { }", "(foreach (define x) (? c owned i32[]{1} owned i32[]{2}) {})"},
        {"var x = c ? { } : { };", error("3:13", unknown_list)},
        {"c ? { 1 } : { 2 };", error("3:5", "The type of this array is not known here. Store it in a variable with a type first.")},
        {"(c ? { } : { }).x;", error("3:6", unknown_list)},
        {"point x = c ? { z = 1 } : p;", error("3:17", "The struct `point` has no field `z`.")},
        {"point x = c ? { } : null;", error("3:15", "A value of the type `point` cannot be null.")},
        {"c ? { } : a;", error("3:5", "Only a struct can be created with an initializer list, and `i32` is not one.")}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(body), expected);
    }

    const std::string functions = "struct point { i32 x; } struct line { i32 z; } func g(point v) { } func g(line v) { } func h(i32 v) { } func h(point v) -> point { return c ? v : { x = 1 }; } bool c;\n";
    parsed_source source(shade::cstring((functions + "func f() { g(c ? { x = 1 } : { x = 2 }); }").c_str()));
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("f")), "g[(? c point{(= x 1)} point{(= x 2)})]");
    expect_errors(functions + "func f() { g(c ? { x = 1 } : { z = 2 }); }", "2:12 None of the functions with this name accepts these arguments.\n");
    expect_errors("struct point { i32 x = 1; } func f(bool c) -> point { return c ? { x = 1 } : { }; }", "");
}

//`<-` moves the value of the chosen branch, and `new` needs an owner (Q193)
TEST(conditional_expressions, owned_objects) {
    const std::string_view owned = "(bool c, owned ref node a, owned ref node b, node v, ref node r)";

    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"owned ref node x <- c ? a : b;", "(define x (<- x (? c a b)))"},
        {"owned ref node x <- c ? new node(1) : a;", "(define x (<- x (? c (new node[1]) a)))"},
        {"owned ref node x := c ? new node(1) : null;", "(define x (:= x (? c (new node[1]) null)))"},
        {"owned ref node x := c ? new node(1) : new node(2);", "(define x (:= x (? c (new node[1]) (new node[2]))))"},
        {"owned ref node x := c ? null : null;", "(define x (:= x (? c null null)))"},
        {"var x := c ? new node(1) : null;", "(define x (:= x (? c (new node[1]) null)))"},
        {"var x <- c ? new node(1) : a;", "(define x (<- x (? c (new node[1]) a)))"},
        {"node x <- c ? v : v;", "(define x (<- x (? c v v)))"},
        {"ref node x := c ? a : b;", "(define x (:= x (? c a b)))"},
        {"owned ref node x := c ? a : null;", error("3:18", "The type `owned ref node` needs `:=` for `null` and `new`, and `<-` for every other value.")},
        {"owned ref node x := c ? a : new node(1);", error("3:18", "The type `owned ref node` needs `:=` for `null` and `new`, and `<-` for every other value.")},
        {"owned ref node x <- c ? a : r;", error("3:18", "A value of the type `node` cannot be moved to `owned ref node`. Both must be a plain value, a `ref`, a `ptr` or an `owned ref`.")},
        {"var x := c ? new node(1) : a;", error("3:7", without_owner)},
        {"ref node x := c ? new node(1) : null;", error("3:12", without_owner)},
        {"a = c ? new node(1) : b;", error("3:3", without_owner)},
        {"node x = c ? new node(1) : v;", error("3:14", without_owner)},
        {"c ? r : new node(1);", error("3:9", without_owner)}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(body, owned), expected);
    }

    EXPECT_EQ(describe_result_type("c ? new node(1) : null;", owned), "owned ref node");
    EXPECT_EQ(describe_result_type("c ? a : r;", owned), "node");

    const std::string functions = "struct node { } func g(owned ref node v) { } func g(i32 v) { }\n";
    expect_errors(functions + "func f(bool c) { g(c ? new node() : null); }", "");
    expect_errors(functions + "func f(bool c, owned ref node a) { g(<- c ? a : null); }", "");
    expect_errors(functions + "func f(bool c, owned ref node a) { g(c ? a : null); }", "2:36 None of the functions with this name accepts these arguments.\n");
    expect_errors(functions + "func f(bool c, owned ref node a) { g(c ? a : new node()); }", "2:36 None of the functions with this name accepts these arguments.\n");
}

TEST(conditional_expressions, errors) {
    constexpr std::string_view missing_colon = "Expected a `:` and a second value after this `?`.";

    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"c ? a;", error("3:3", missing_colon)},
        {"c ? a, b;", error("3:3", missing_colon)},
        {"c ? (a : b);", error("3:3", missing_colon)},
        {"c ? c ? a : b;", error("3:3", missing_colon)},
        {"? a : b;", error("3:1", "`?` has no value to its left.")},
        {"c + ? a : b;", error("3:3", "`+` has no value to its right.")},
        {"c ? : b;", error("3:5", "Expected an expression.")},
        {"c ? a : ;", error("3:9", "Expected an expression.")},
        {"c ? a : b : a;", error("3:11", unknown_token)},
        {"a : b;", error("3:3", unknown_token)},
        {"c ? missing : b;", error("3:5", unknown_token)},
        {"c ? a : missing;", error("3:9", unknown_token)},
        {"missing ? a : b;", error("3:1", unknown_token)},
        //both branches must have a value (Q194)
        {"c ? nothing() : nothing();", error("3:5", no_value)},
        {"c ? a : nothing();", error("3:9", no_value)},
        {"c ? null : nothing();", error("3:12", no_value)},
        {"c ? { } : nothing();", error("3:11", no_value)}
    }) {
        SCOPED_TRACE(body);
        EXPECT_EQ(describe(body), expected);
    }

    EXPECT_FALSE(describe("(c ? a : b) = 5;").starts_with("("));
    EXPECT_FALSE(describe("(c ? r : t).x = 5;").starts_with("("));
    EXPECT_FALSE(describe("c ? a = 1 : b;").starts_with("("));
    EXPECT_FALSE(describe("c ? a : b = 1;").starts_with("("));
}

//see /docs/language/generics/using-parameters.md
TEST(conditional_expressions, generic_code) {
    const std::string code = R"(
        func largest<T>(T a, T b) -> T { return a > b ? a : b; }
        func or_null<T>(bool c, T a) { c ? a : null; }
        func or_list<T>(bool c, T a) { c ? a : { x = 1 }; }
        func or_zero<T>(bool c, T a) { c ? a : T(); c ? a : 5; }
        struct point { i32 x; }
    )";
    parsed_source source(shade::cstring((code + "func f(point p, ref point r) { largest(1, 2); largest(\"a\", \"b\"); or_null(true, \"a\"); or_null<ref point>(true, r); or_list(true, p); or_zero(true, 1.5); }").c_str()));
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("largest<i64>")), "(return (? (> a b) a b))");
    EXPECT_EQ(describe_type_of(source.get_function("largest<string>")->ast->at(0).get_child_node(1)), "string");
    EXPECT_EQ(describe_type_of(source.get_function("or_null<ref point>")->ast->at(0)), "ref point");
    EXPECT_EQ(describe_function(source.get_function("or_list<point>")), "(? c a point{(= x 1)})");
    EXPECT_EQ(describe_type_of(source.get_function("or_zero<f64>")->ast->at(1)), "f64");

    EXPECT_TRUE(parsed_source(shade::cstring((code + "\nfunc f() { or_null(true, 5); }").c_str())).describe_errors().contains("A value of the type `i64` cannot be null"));
    expect_errors("func f<T>(bool c, T a) { c ? a : g(); c ? 1 : g(); } func g() { }", "1:34 " + std::string(no_value) + "\n1:47 " + std::string(no_value) + "\n");
}

//see /docs/language/functions.md#default-values
TEST(conditional_expressions, constant_expressions) {
    parsed_source source("struct s { i32 a = true ? 1 : 2; owned i32[] b := false ? { 1 } : i32[2]; point c = true ? { x = 1 } : { }; } struct point { i32 x = 1; } func f(string a = true ? \"a\" : null) { }");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_signature(source.get_function("f")), "(string a = (? true \"a\" null))");
    const auto *const type = source.context.get_program_structure().get_type_definition("s");
    EXPECT_EQ(describe_node(*type->fields.at(0).variable_expression), "(? true 1 2)");
    EXPECT_EQ(describe_node(*type->fields.at(1).variable_expression), "(? false owned i32[]{1} (new owned i32[] 2))");
    EXPECT_EQ(describe_node(*type->fields.at(2).variable_expression), "(? true point{(= x 1)} point{})");

    EXPECT_TRUE(parsed_source("struct s { i32 a; i32 b = true ? a : 2; }").describe_errors().starts_with("1:34 Expected a constant expression."));
    expect_errors("struct node { i32 x; owned node[] next := true ? { { x = 1 } } : { }; }", "1:48 This default value would be infinite, because the values in it need the same default value again.\n");

    //the value is known, but the compiler cannot calculate it yet
    EXPECT_EQ(describe("i32[a][true ? 4 : 5];"), error("3:8", "A conversion of a floating-point value or a `? :` cannot be used after the first size yet. Write the number itself, or use a constant."));
    EXPECT_EQ(describe("i32[a][c ? 4 : 5];"), "(new owned i32[][] a (? c 4 5))");
}

TEST(conditional_expressions, damaged_source_does_not_crash) {
    const parsed_source undamaged("struct p { i32 x; } func f(bool c, p a, i32[] b) -> u64 { p d = c ? a : { x = c ? 1 : 2 }; owned i32[] e := c ? { 1 } : null; (c ? d : a).x; return lengthof(c ? b : e); }");
    ASSERT_EQ(undamaged.describe_errors(), "");
    const auto &tokens = undamaged.tokens;

    const auto parse = [](const std::vector<shade::language_token> &damaged_tokens) {
        shade::compile_context context;
        auto parser = shade::parser(context, damaged_tokens);
        parser.first_mapping_pass();
        parser.second_parsing_pass();
    };

    for (size_t index = 0; index < tokens.size(); ++index) {
        SCOPED_TRACE("token " + std::to_string(index) + ": " + tokens[index].text.to_c_string());

        auto without_token = tokens;
        without_token.erase(without_token.begin() + static_cast<std::ptrdiff_t>(index));
        EXPECT_NO_THROW(parse(without_token));

        for (const auto &replacement : tokens) {
            auto replaced = tokens;
            replaced[index] = replacement;
            EXPECT_NO_THROW(parse(replaced)) << replacement.text.to_c_string();
        }
    }
}
