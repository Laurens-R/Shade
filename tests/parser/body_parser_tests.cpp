//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/ast/ast_node.hpp>
#include <compiler/meta/function_definition.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

using shade::ast_node_types;

static shade::cstring in_function(const std::string_view body) {
    return shade::cstring("func g() { } func f(i32 a, i32 b) { ") + body + " }";
}

TEST(body_parser, conditional_branches) {
    parsed_source source(in_function("if (a > 1) { g(); } else if (b > 2) { g(); g(); } else if (b > 3) { } else { g(); }"));
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    EXPECT_EQ(describe_function(source.get_function("f")), "(if (> a 1) {g[]}) (else-if (> b 2) {g[] g[]}) (else-if (> b 3) {}) (else {g[]})");

    const auto &nodes = *source.get_function("f")->ast;
    ASSERT_EQ(nodes.size(), 4);

    EXPECT_EQ(nodes[0].type, ast_node_types::conditional);
    ASSERT_EQ(nodes[0].get_argument_node_count(), 1);
    EXPECT_EQ(describe_node(nodes[0].get_argument_node(0)), "(> a 1)");
    EXPECT_EQ(nodes[0].get_child_node_count(), 1);

    EXPECT_EQ(nodes[1].type, ast_node_types::conditional_else_if);
    ASSERT_EQ(nodes[1].get_argument_node_count(), 1);
    EXPECT_EQ(describe_node(nodes[1].get_argument_node(0)), "(> b 2)");
    EXPECT_EQ(nodes[1].get_child_node_count(), 2);

    EXPECT_EQ(nodes[2].type, ast_node_types::conditional_else_if);
    EXPECT_EQ(describe_node(nodes[2].get_argument_node(0)), "(> b 3)");
    EXPECT_EQ(nodes[2].get_child_node_count(), 0);

    EXPECT_EQ(nodes[3].type, ast_node_types::conditional_else);
    EXPECT_EQ(nodes[3].get_argument_node_count(), 0);
    EXPECT_EQ(nodes[3].get_child_node_count(), 1);
}

TEST(body_parser, for_loop) {
    parsed_source source(in_function("for (i32 i = (0); i < (a + 1); i = i + 1) { g(); i = 2; }"));
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    EXPECT_EQ(describe_function(source.get_function("f")), "(for (define i (= i 0)) (< i (+ a 1)) (= i (+ i 1)) {g[] (= i 2)})");

    const auto &nodes = *source.get_function("f")->ast;
    ASSERT_EQ(nodes.size(), 1);
    EXPECT_EQ(nodes[0].type, ast_node_types::loop_for);
    ASSERT_EQ(nodes[0].get_argument_node_count(), 3);
    EXPECT_EQ(describe_node(nodes[0].get_argument_node(0)), "(define i (= i 0))");
    EXPECT_EQ(describe_node(nodes[0].get_argument_node(1)), "(< i (+ a 1))");
    EXPECT_EQ(describe_node(nodes[0].get_argument_node(2)), "(= i (+ i 1))");
    EXPECT_EQ(nodes[0].get_child_node_count(), 2);
}

TEST(body_parser, for_loop_with_existing_variable_and_call) {
    parsed_source source(in_function("for (a = 0; a < 10; g()) { }"));
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    EXPECT_EQ(describe_function(source.get_function("f")), "(for (= a 0) (< a 10) g[] {})");
}

TEST(body_parser, for_loop_variable_without_initial_value) {
    parsed_source source(in_function("for (i32 i; i < 10; i = i + 1) { }"));
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    EXPECT_EQ(describe_function(source.get_function("f")), "(for (define i) (< i 10) (= i (+ i 1)) {})");
}

TEST(body_parser, while_loop) {
    parsed_source source(in_function("while (a < b) { a = a + 1; }"));
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    EXPECT_EQ(describe_function(source.get_function("f")), "(while (< a b) {(= a (+ a 1))})");

    const auto &nodes = *source.get_function("f")->ast;
    ASSERT_EQ(nodes.size(), 1);
    EXPECT_EQ(nodes[0].type, ast_node_types::loop_while);
    ASSERT_EQ(nodes[0].get_argument_node_count(), 1);
    EXPECT_EQ(describe_node(nodes[0].get_argument_node(0)), "(< a b)");
    ASSERT_EQ(nodes[0].get_child_node_count(), 1);
    EXPECT_EQ(describe_node(nodes[0].get_child_node(0)), "(= a (+ a 1))");
}

TEST(body_parser, nested_bodies_use_the_names_of_the_function) {
    parsed_source source(in_function("i32 c = 1; if (a) { while (b) { for (i32 i = 0; i < c; i = i + a) { i32 d = c + i; d = b; } } }"));
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    EXPECT_EQ(describe_function(source.get_function("f")), "(define c (= c 1)) (if a {(while b {(for (define i (= i 0)) (< i c) (= i (+ i a)) {(define d (= d (+ c i))) (= d b)})})})");

    const auto &loop = source.get_function("f")->ast->at(1).get_child_node(0).get_child_node(0);
    ASSERT_EQ(loop.type, ast_node_types::loop_for);
    ASSERT_EQ(loop.get_child_node_count(), 2);
    EXPECT_EQ(describe_node(loop.get_child_node(0)), "(define d (= d (+ c i)))");
}

TEST(body_parser, empty_statement) {
    parsed_source source(in_function("; g(); ;"));
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    EXPECT_EQ(describe_function(source.get_function("f")), "<empty> g[] <empty>");

    const auto &nodes = *source.get_function("f")->ast;
    ASSERT_EQ(nodes.size(), 3);
    EXPECT_EQ(nodes[0].type, ast_node_types::empty);
    EXPECT_EQ(nodes[2].type, ast_node_types::empty);
}

TEST(body_parser, invalid_headers) {
    for (const std::string_view body : {
        "if () { }", "if (a = 5) { }", "if (i32 c = 5) { }", "if (a b) { }",
        "while () { }", "while (a = 5) { }",
        "for () { }", "for (;;) { }", "for (a = 0; ; a = 1) { }", "for (; a < 1; a = 1) { }", "for (a = 0; a < 1; ) { }",
        "for (a = 0; a < 1) { }", "for (a = 0; a < 1; a = 1; a = 2) { }", "for (a = 0; a < 1; a = 1;) { }",
        "for (a = 0; a = 1; a = 1) { }", "for (a; a < 1; a = 1) { }", "for (a = 0; a < 1; i32 c = 1) { }", "for (a = 0; a < 1; i32 c) { }", "for (a = 0; i32 c; a = 1) { }", "if (i32 c) { }"
    }) {
        SCOPED_TRACE(body);
        parsed_source source(in_function(body));
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
        EXPECT_EQ(describe_function(source.get_function("f")), "<error>");
    }

    for (const std::string_view body : {"if (a) { } else if () { }", "if (a) { } else if (a = 5) { }"}) {
        SCOPED_TRACE(body);
        parsed_source source(in_function(body));
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
        EXPECT_EQ(describe_function(source.get_function("f")), "(if a {}) <error>");
    }
}

TEST(body_parser, variable_scope) {
    const std::vector<std::pair<std::string_view, std::string_view>> valid_bodies = {
        {"if (a) { i32 c = 1; } i32 c = 2;", "(if a {(define c (= c 1))}) (define c (= c 2))"},
        {"if (a) { i32 c = 1; } else { i32 c = 2; }", "(if a {(define c (= c 1))}) (else {(define c (= c 2))})"},
        {"for (i32 i = 0; i < 1; i = i + 1) { } for (i32 i = 0; i < 1; i = i + 1) { }",
         "(for (define i (= i 0)) (< i 1) (= i (+ i 1)) {}) (for (define i (= i 0)) (< i 1) (= i (+ i 1)) {})"},
        {"while (a) { i32 c = 1; } if (b) { i32 c = 1; c = 2; }", "(while a {(define c (= c 1))}) (if b {(define c (= c 1)) (= c 2)})"},
        {"while (a) { i32 c; c = c + 1; } i32 c;", "(while a {(define c) (= c (+ c 1))}) (define c)"}
    };

    for (const auto &[body, expected] : valid_bodies) {
        SCOPED_TRACE(body);
        parsed_source source(in_function(body));
        EXPECT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
        EXPECT_EQ(describe_function(source.get_function("f")), expected);
    }

    //only the statement with the error is affected, the rest of the body is still parsed.
    const std::vector<std::pair<std::string_view, std::string_view>> invalid_bodies = {
        {"i32 a = 1;", "<error>"},
        {"i32 c = 1; i32 c = 2;", "(define c (= c 1)) <error>"},
        {"i32 c = 1; if (a) { i32 c = 2; }", "(define c (= c 1)) (if a {<error>})"},
        {"if (b) { i32 a = 1; }", "(if b {<error>})"},
        {"i32 i = 1; for (i32 i = 0; i < 1; i = i + 1) { }", "(define i (= i 1)) <error>"},
        {"for (i32 i = 0; i < 1; i = i + 1) { i32 i = 1; }", "(for (define i (= i 0)) (< i 1) (= i (+ i 1)) {<error>})"},
        {"if (a) { i32 c = 1; } c = 2;", "(if a {(define c (= c 1))}) <error>"},
        {"for (i32 i = 0; i < 1; i = i + 1) { } i = 1;", "(for (define i (= i 0)) (< i 1) (= i (+ i 1)) {}) <error>"},
        {"while (a) { i32 c = 1; } g(c);", "(while a {(define c (= c 1))}) <error>"},
        {"c = 1; i32 c = 1;", "<error> (define c (= c 1))"},
        {"i32 a;", "<error>"},
        {"i32 c; i32 c;", "(define c) <error>"},
        {"i32 c; if (a) { i32 c; }", "(define c) (if a {<error>})"},
        {"if (a) { i32 c; } c = 1;", "(if a {(define c)}) <error>"}
    };

    for (const auto &[body, expected] : invalid_bodies) {
        SCOPED_TRACE(body);
        parsed_source source(in_function(body));
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
        EXPECT_EQ(describe_function(source.get_function("f")), expected);
    }
}

//see /docs/language/variables.md#scope
TEST(body_parser, variable_in_its_own_initial_value) {
    const std::string message = " This variable has no value yet, because its declaration has not run at this point.\n";

    for (const auto &[body, expected, position] : std::vector<std::tuple<std::string, std::string_view, std::string_view>>{
        {"i32 c = c;", "<error>", "2:9"},
        {"i32 c = 1 + g(2 * (c)); c = c + 1;", "<error> (= c (+ c 1))", "2:20"},
        {"if (1) { i32 c = c; }", "(if 1 {<error>})", "2:18"},
        {"for (i32 i = i; i; i = i + 1) { }", "<error>", "2:14"},
        //the variable of the module is hidden
        {"i32 v = v;", "<error>", "2:9"},
        {"i32 c = 1; if (c) { i32 d = c; c = d; } c = c;", "(define c (= c 1)) (if c {(define d (= d c)) (= c d)}) (= c c)", ""},
        {"i32 v = ::v; v;", "(define v (= v v)) v", ""},
        {"i32 w = later; w;", "(define w (= w later)) w", ""}
    }) {
        SCOPED_TRACE(body);
        parsed_source source(("i32 v = 1; func g(i32 x) -> i32 { return x; } func f() {\n" + body + " } i32 later = 1;").c_str());
        EXPECT_EQ(source.describe_errors(), position.empty() ? "" : std::string(position) + message);
        EXPECT_EQ(describe_function(source.get_function("f")), expected);
    }

    //the error in the declaration is the only one
    expect_errors("func f() {\nowned i32 a = a; }", "2:1 Invalid combination of type modifiers.\n");

    //this does not depend on the argument, so it is only reported in the generic code
    expect_errors("func f<T>() {\nT a = a; } func g() { f<i32>(); f<u8>(); }", "2:7" + message);
}
