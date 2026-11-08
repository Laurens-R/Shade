//
// Created by Laurens Ruijtenberg on 06/11/2026.
//

#include <gtest/gtest.h>

#include <shared/utils/cstring.hpp>
#include <compiler/lexer/lexer.hpp>
#include <compiler/parser/parser.hpp>
#include <compiler/parser/parser_range_keys.hpp>
#include <compiler/parser/expressionparser.hpp>
#include <compiler/meta/function_definition.hpp>
#include <compiler/ast/ast_node.hpp>

TEST(expression_parser, basic_parser) {
    shade::compile_context context;
    constexpr const char * source = R"(
        10 * 20 / 12;
    )";

    auto lex = shade::lexer(source, context);
    const auto tokens = lex.tokenize();

    auto & program = context.get_program_structure();
    auto enode= shade::expression_parser::parse(tokens, 0, tokens.size() - 1, shade::host_type::module, program.get_global_module(), context);

    ASSERT_EQ(enode.type, shade::ast_node_types::operation);
    ASSERT_EQ(enode.value, "/");
    ASSERT_EQ(enode.get_child_node_count(), 2);
    ASSERT_EQ(enode.get_child_node(0).get_child_node_count(), 2);
    ASSERT_EQ(enode.get_child_node(0).type, shade::ast_node_types::operation);
    ASSERT_EQ(enode.get_child_node(0).value, "*");
    ASSERT_EQ(enode.get_child_node(0).get_child_node(0).type, shade::ast_node_types::constant_value);
    ASSERT_EQ(enode.get_child_node(0).get_child_node(0).value, "10");
    ASSERT_EQ(enode.get_child_node(0).get_child_node(1).type, shade::ast_node_types::constant_value);
    ASSERT_EQ(enode.get_child_node(0).get_child_node(1).value, "20");
    ASSERT_EQ(enode.get_child_node(1).type, shade::ast_node_types::constant_value);
    ASSERT_EQ(enode.get_child_node(1).value, "12");
}