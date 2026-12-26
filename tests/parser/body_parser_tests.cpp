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
    EXPECT_EQ(describe_function(source.get_function("f")), "(define c (= c 1)) (if bool(a) {(while bool(b) {(for (define i (= i 0)) (< i c) (= i (+ i a)) {(define d (= d (+ c i))) (= d b)})})})");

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
        EXPECT_EQ(describe_function(source.get_function("f")), "(if bool(a) {}) <error>");
    }
}

TEST(body_parser, variable_scope) {
    const std::vector<std::pair<std::string_view, std::string_view>> valid_bodies = {
        {"if (a) { i32 c = 1; } i32 c = 2;", "(if bool(a) {(define c (= c 1))}) (define c (= c 2))"},
        {"if (a) { i32 c = 1; } else { i32 c = 2; }", "(if bool(a) {(define c (= c 1))}) (else {(define c (= c 2))})"},
        {"for (i32 i = 0; i < 1; i = i + 1) { } for (i32 i = 0; i < 1; i = i + 1) { }",
         "(for (define i (= i 0)) (< i 1) (= i (+ i 1)) {}) (for (define i (= i 0)) (< i 1) (= i (+ i 1)) {})"},
        {"while (a) { i32 c = 1; } if (b) { i32 c = 1; c = 2; }", "(while bool(a) {(define c (= c 1))}) (if bool(b) {(define c (= c 1)) (= c 2)})"},
        {"while (a) { i32 c; c = c + 1; } i32 c;", "(while bool(a) {(define c) (= c (+ c 1))}) (define c)"}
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
        {"i32 c = 1; if (a) { i32 c = 2; }", "(define c (= c 1)) (if bool(a) {<error>})"},
        {"if (b) { i32 a = 1; }", "(if bool(b) {<error>})"},
        {"i32 i = 1; for (i32 i = 0; i < 1; i = i + 1) { }", "(define i (= i 1)) <error>"},
        {"for (i32 i = 0; i < 1; i = i + 1) { i32 i = 1; }", "(for (define i (= i 0)) (< i 1) (= i (+ i 1)) {<error>})"},
        {"if (a) { i32 c = 1; } c = 2;", "(if bool(a) {(define c (= c 1))}) <error>"},
        {"for (i32 i = 0; i < 1; i = i + 1) { } i = 1;", "(for (define i (= i 0)) (< i 1) (= i (+ i 1)) {}) <error>"},
        {"while (a) { i32 c = 1; } g(c);", "(while bool(a) {(define c (= c 1))}) <error>"},
        {"c = 1; i32 c = 1;", "<error> (define c (= c 1))"},
        {"i32 a;", "<error>"},
        {"i32 c; i32 c;", "(define c) <error>"},
        {"i32 c; if (a) { i32 c; }", "(define c) (if bool(a) {<error>})"},
        {"if (a) { i32 c; } c = 1;", "(if bool(a) {(define c)}) <error>"}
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
        {"if (1) { i32 c = c; }", "(if bool(1) {<error>})", "2:18"},
        {"for (i32 i = i; i; i = i + 1) { }", "<error>", "2:14"},
        //the variable of the module is hidden
        {"i32 v = v;", "<error>", "2:9"},
        {"i32 c = 1; if (c) { i32 d = c; c = d; } c = c;", "(define c (= c 1)) (if bool(c) {(define d (= d c)) (= c d)}) (= c c)", ""},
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

//see /docs/language/statements.md#break-and-continue
TEST(body_parser, break_and_continue) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"while (a) { break; }", "(while bool(a) {break})"},
        {"while (a) { continue; g(); }", "(while bool(a) {continue g[]})"},
        {"for (a = 0; a < 1; a = 1) { break; }", "(for (= a 0) (< a 1) (= a 1) {break})"},
        {"owned i32[] c := { 1 }; foreach (i32 x in c) { continue; }", "(define c (:= c owned i32[]{1})) (foreach (define x) c {continue})"},
        {"while (a) { if (b) { break; } else if (a) { continue; } else { if (a) { break; } } }", "(while bool(a) {(if bool(b) {break}) (else-if bool(a) {continue}) (else {(if bool(a) {break})})})"},
        {"while (a) { while (b) { break; } continue; }", "(while bool(a) {(while bool(b) {break}) continue})"}
    }) {
        SCOPED_TRACE(body);
        parsed_source source(in_function(body));
        EXPECT_EQ(source.describe_errors(), "");
        EXPECT_EQ(describe_function(source.get_function("f")), expected);
    }

    parsed_source source("while (1) { break; } if (1) { while (1) { if (1) { continue; } } }");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_module(source.get_module("")), "(while bool(1) {break}) (if bool(1) {(while bool(1) {(if bool(1) {continue})})})");

    const auto &loop = source.get_module("")->ast->at(0);
    EXPECT_EQ(loop.get_child_node(0).type, ast_node_types::break_statement);
    EXPECT_EQ(loop.get_child_node(0).get_child_node_count(), 0);
}

TEST(body_parser, invalid_break_and_continue) {
    const std::string outside_loop = " This can only be used in the body of a `for`, `foreach` or `while`.\n";
    const std::string not_at_end = " Only a `;` can follow `break` or `continue`.\n";
    const std::string unknown_token = " Could not parse expression. Unknown token found.\n";

    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"break;", "2:1" + outside_loop},
        {"continue;", "2:1" + outside_loop},
        {"if (a) { break; }", "2:10" + outside_loop},
        {"while (a) { } break;", "2:15" + outside_loop},
        {"while (a) { break 2; }", "2:19" + not_at_end},
        {"while (a) { continue g(); }", "2:22" + not_at_end},
        {"while (a) { a = break; }", "2:17" + unknown_token},
        {"while (break) { }", "2:8" + unknown_token},
        {"for (a = 0; a < 1; break) { }", "2:20" + unknown_token}
    }) {
        SCOPED_TRACE(body);
        expect_errors("func g() { } func f(i32 a, i32 b) {\n" + std::string(body) + " }", expected);
    }

    expect_errors("break; module m { if (1) { continue; } }", "1:1" + outside_loop + "1:28" + outside_loop);
}

//see /docs/compiler/parser/bodies.md#blocks
TEST(body_parser, blocks) {
    for (const auto &[body, nodes] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"{ }", "(block {})"},
        {"{ g(); { a = b; } } g();", "(block {g[] (block {(= a b)})}) g[]"},
        {"if (a) { { g(); } } { }", "(if bool(a) {(block {g[]})}) (block {})"},
        {"{ i32 c = 1; a = c; } i32 c = 2;", "(block {(define c (= c 1)) (= a c)}) (define c (= c 2))"},
        {"{ };", "(block {})"},
        {"while (a) { { break; } { { continue; } } }", "(while bool(a) {(block {break}) (block {(block {continue})})})"},
        {"{ return; }", "(block {return})"}
    }) {
        SCOPED_TRACE(body);
        parsed_source source(in_function(body));
        EXPECT_EQ(source.describe_errors(), "");
        EXPECT_EQ(describe_function(source.get_function("f")), nodes);
    }
}

TEST(body_parser, invalid_blocks) {
    for (const auto &[body, errors] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"{ i32 c; }\nc = 1;", "2:1 Variable not found. Make sure to declare it at a valid scope.\n"},
        {"\n{ i32 a; }", "2:7 A variable or parameter with this name already exists in this scope.\n"},
        {"\n{ break; }", "2:3 This can only be used in the body of a `for`, `foreach` or `while`.\n"}
    }) {
        SCOPED_TRACE(body);
        const parsed_source source(in_function(body));
        EXPECT_EQ(source.describe_errors(), errors);
    }

    expect_errors("struct a { { } }", "1:12 Statements are not allowed in a struct: use a method instead.\n");
}

TEST(body_parser, blocks_in_a_module) {
    parsed_source source("i32 a; { i32 b = a; { b = 2; } } i32 b = 3; module m { { a = 1; } }");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_module(source.get_module("")), "(define a) (block {(define b (= b a)) (block {(= b 2)})}) (define b (= b 3))");
    EXPECT_EQ(describe_module(source.get_module("m")), "(block {(= a 1)})");

    expect_errors("i32 a;\n{ i32 a; }", "2:7 A variable or parameter with this name already exists in this scope.\n");
    expect_errors("{ i32 b; }\nfunc f() { b = 1; }", "2:12 Variable not found. Make sure to declare it at a valid scope.\n");
}

TEST(body_parser, blocks_in_generic_code) {
    parsed_source source("func f<T>(T x) { { T y = x; } } func g() { f(1); }");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("f<i64>")), "(block {(define y (= y x))})");
}
