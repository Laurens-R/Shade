//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <format>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "analyzed_source.hpp"

/// The body of the function `f` after the analysis, which must not give errors.
static std::string get_body(const std::string_view code) {
    SCOPED_TRACE(code);
    analyzed_source source(code);
    EXPECT_EQ(source.describe_errors(), "");

    return describe_function(source.get_function("f"));
}

TEST(conversion, values_of_variables) {
    EXPECT_EQ(get_body("func f(i32 i) { i64 a = i; a = i; a <- i; }"), "(define a (= a i64(i))) (= a i64(i)) (<- a i64(i))");
    EXPECT_EQ(get_body("func f(i32 i) { string a = i; bool b = i; }"), "(define a (= a string(i))) (define b (= b bool(i)))");
    EXPECT_EQ(get_body("struct p { i64 x; } func f(i32 i) { p a = { x = i }; owned i64[] b := { i, 1 }; }"), "(define a (= a p{(= x i64(i))})) (define b (:= b owned i64[]{i64(i) 1}))");
}

TEST(conversion, same_type) {
    EXPECT_EQ(get_body("struct p { i32 x; } func f(i32 i, ref i32 r, p s, ref p t) { i32 a = i; a = r; ref i32 b := r; s = t; b = i; }"), "(define a (= a i)) (= a r) (define b (:= b r)) (= s t) (= b i)");
    EXPECT_EQ(get_body("func f(i32[2] g, ptr i32 p) { i32[] a := g; ptr ptr i32 q := p; ptr i32 x := 0xFF; string s = null; }"), "(define a (:= a g)) (define q (:= q p)) (define x (:= x 0xFF)) (define s (= s null))");
}

TEST(conversion, arguments_and_statements) {
    EXPECT_EQ(get_body("func g(i64 a, const ref string b) { } func f(i32 i) { g(i, i); g(<- i, \"x\"); }"), "g[i64(i) string(i)] g[i64((<- i)) \"x\"]");
    EXPECT_EQ(get_body("func f(i32 i) -> i64 { if (i == 1) { exit u8(1); } return i; }"), "(if (== i 1) {(exit i32(u8(1)))}) (return i64(i))");
    //a conversion inside a value that is converted itself
    EXPECT_EQ(get_body("func g(i64 a) -> i32 { return 1; } func f(i32 i) { string a = g(i); }"), "(define a (= a string(g[i64(i)])))");
}

TEST(conversion, literals) {
    analyzed_source source("func g(u8 a) { } func f(bool c) -> i16 { i32 a = 1 + 2; u8 b = c ? 1 : 2; f32 d = 1; g(3); g(<- 4); return 5; }");
    ASSERT_EQ(source.describe_errors(), "");
    const auto &body = *source.get_function("f")->ast;
    const auto get_value = [&body](const size_t index) -> const shade::ast_node & { return body[index].get_child_node(0).get_child_node(1); };

    EXPECT_EQ(describe_function(source.get_function("f")), "(define a (= a (+ 1 2))) (define b (= b (? c 1 2))) (define d (= d 1)) g[3] g[(<- 4)] (return 5)");
    EXPECT_EQ(describe_type_of(get_value(0)), "i32");
    EXPECT_EQ(describe_type_of(get_value(0).get_child_node(0)), "i32");
    EXPECT_EQ(describe_type_of(get_value(1)), "u8");
    EXPECT_EQ(describe_type_of(get_value(1).get_argument_node(2)), "u8");
    EXPECT_EQ(describe_type_of(get_value(2)), "f32");
    EXPECT_EQ(describe_type_of(body[3].get_argument_node(0)), "u8");
    EXPECT_EQ(describe_type_of(body[4].get_argument_node(0)), "u8");
    EXPECT_EQ(describe_type_of(body[4].get_argument_node(0).get_child_node(0)), "u8");
    EXPECT_EQ(describe_type_of(body[5].get_child_node(1)), "i16");
}

TEST(conversion, not_with_an_error) {
    analyzed_source source("func f(i32 i) { i64 a = i; i32 b = \"x\"; } i64 c = i32(1); i32 d = \"x\"; module m { i64 e = i32(1); }");
    EXPECT_EQ(source.context.get_errors().size(), 2);
    EXPECT_EQ(describe_function(source.get_function("f")), "(define a (= a i)) (define b (= b \"x\"))");
    EXPECT_EQ(describe_module(source.get_module("")), "(define c (= c i32(1))) (define d (= d \"x\"))");
    EXPECT_EQ(describe_module(source.get_module("m")), "(define e (= e i64(i32(1))))");
}

TEST(conversion, default_values) {
    analyzed_source source("struct s { string a = 5; f32 b = 1; } func g(string a = 5, u8 b = 1) { }");
    ASSERT_EQ(source.describe_errors(), "");
    const auto &fields = source.context.get_program_structure().get_type_definition("s")->fields;
    EXPECT_EQ(describe_node(*fields[0].variable_expression), "string(5)");
    EXPECT_EQ(describe_type_of(*fields[1].variable_expression), "f32");
    EXPECT_EQ(describe_signature(source.get_function("g")), "(string a = string(5), u8 b = 1)");
}

TEST(conversion, instances) {
    //each instance needs another conversion, and the template keeps the value as it is written
    analyzed_source source("struct s<T> { T a = 5; } func f(s<string> x, s<u8> y, s<i64> z) { }");
    ASSERT_EQ(source.describe_errors(), "");
    const auto &parameters = source.get_function("f")->arguments;
    const auto &template_field = source.context.get_program_structure().get_type_definition("s", 1)->fields[0];
    EXPECT_EQ(describe_node(*parameters[0].type.type->fields[0].variable_expression), "string(5)");
    EXPECT_EQ(describe_type_of(*parameters[1].type.type->fields[0].variable_expression), "u8");
    EXPECT_EQ(describe_type_of(*parameters[2].type.type->fields[0].variable_expression), "i64");
    EXPECT_EQ(describe_type_of(*template_field.variable_expression), "i64");
}

TEST(conversion, constant_keeps_its_value) {
    analyzed_source source("func f() { const i32 a = 1 + 2; i64 b = a; i32[a] c; }");
    ASSERT_EQ(source.describe_errors(), "");
    const auto &constant = *source.get_function("f")->variables[0].variable_expression;
    EXPECT_EQ(describe_type_of(constant), describe_type_of(constant.get_child_node(0)));
    EXPECT_EQ(describe_node(source.get_function("f")->ast->at(1)), "(define b (= b i64(a)))");
}
