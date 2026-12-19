//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include <gtest/gtest.h>

#include "parsed_source.hpp"

using shade::ast_node_types;

static shade::cstring in_function(const char * body) {
    return shade::cstring("func g() { } func f(i32 a, i32 b) { ") + body + " }";
}

TEST(body_parser, conditional_branches) {
    parsed_source source(in_function("if (a > 1) { g(); } else if (b > 2) { g(); g(); } else if (b > 3) { } else { g(); }"));
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    const auto & nodes = *source.get_function("f")->ast;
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

    const auto & nodes = *source.get_function("f")->ast;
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
    EXPECT_EQ(describe_node(source.get_function("f")->ast->at(0).get_argument_node(2)), "g[]");
}

TEST(body_parser, for_loop_variable_without_initial_value) {
    parsed_source source(in_function("for (i32 i; i < 10; i = i + 1) { }"));
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    EXPECT_EQ(describe_node(source.get_function("f")->ast->at(0).get_argument_node(0)), "(define i)");
}

TEST(body_parser, while_loop) {
    parsed_source source(in_function("while (a < b) { a = a + 1; }"));
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    const auto & nodes = *source.get_function("f")->ast;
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

    const auto & loop = source.get_function("f")->ast->at(1).get_child_node(0).get_child_node(0);
    ASSERT_EQ(loop.type, ast_node_types::loop_for);
    ASSERT_EQ(loop.get_child_node_count(), 2);
    EXPECT_EQ(describe_node(loop.get_child_node(0)), "(define d (= d (+ c i)))");
}

TEST(body_parser, empty_statement) {
    parsed_source source(in_function("; g(); ;"));
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    const auto & nodes = *source.get_function("f")->ast;
    ASSERT_EQ(nodes.size(), 3);
    EXPECT_EQ(nodes[0].type, ast_node_types::empty);
    EXPECT_EQ(nodes[2].type, ast_node_types::empty);
}

TEST(body_parser, invalid_headers) {
    for (const auto * body : {
        "if () { }", "if (a = 5) { }", "if (i32 c = 5) { }", "if (a b) { }", "if (a) { } else if () { }", "if (a) { } else if (a = 5) { }",
        "while () { }", "while (a = 5) { }",
        "for () { }", "for (;;) { }", "for (a = 0; ; a = 1) { }", "for (; a < 1; a = 1) { }", "for (a = 0; a < 1; ) { }",
        "for (a = 0; a < 1) { }", "for (a = 0; a < 1; a = 1; a = 2) { }", "for (a = 0; a < 1; a = 1;) { }",
        "for (a = 0; a = 1; a = 1) { }", "for (a; a < 1; a = 1) { }", "for (a = 0; a < 1; i32 c = 1) { }", "for (a = 0; a < 1; i32 c) { }", "for (a = 0; i32 c; a = 1) { }", "if (i32 c) { }"
    }) {
        SCOPED_TRACE(body);
        parsed_source source(in_function(body));
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
    }
}

TEST(body_parser, variable_scope) {
    for (const auto * body : {
        "if (a) { i32 c = 1; } i32 c = 2;",
        "if (a) { i32 c = 1; } else { i32 c = 2; }",
        "for (i32 i = 0; i < 1; i = i + 1) { } for (i32 i = 0; i < 1; i = i + 1) { }",
        "while (a) { i32 c = 1; } if (b) { i32 c = 1; c = 2; }",
        "while (a) { i32 c; c = c + 1; } i32 c;"
    }) {
        SCOPED_TRACE(body);
        parsed_source source(in_function(body));
        EXPECT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    }

    for (const auto * body : {
        "i32 a = 1;", "i32 c = 1; i32 c = 2;", "i32 c = 1; if (a) { i32 c = 2; }", "if (b) { i32 a = 1; }",
        "i32 i = 1; for (i32 i = 0; i < 1; i = i + 1) { }", "for (i32 i = 0; i < 1; i = i + 1) { i32 i = 1; }",
        "if (a) { i32 c = 1; } c = 2;", "for (i32 i = 0; i < 1; i = i + 1) { } i = 1;", "while (a) { i32 c = 1; } g(c);",
        "c = 1; i32 c = 1;", "i32 a;", "i32 c; i32 c;", "i32 c; if (a) { i32 c; }", "if (a) { i32 c; } c = 1;"
    }) {
        SCOPED_TRACE(body);
        parsed_source source(in_function(body));
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
    }
}
