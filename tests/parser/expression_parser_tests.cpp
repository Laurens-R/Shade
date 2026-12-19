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

TEST(expression_parser, function_in_module) {
    shade::compile_context context;
    const auto tokens = shade::lexer("module m { func g() { } }", context).tokenize();
    auto parser = shade::parser(context, tokens);
    parser.first_mapping_pass();
    parser.second_parsing_pass();

    auto & program = context.get_program_structure();
    const auto expression_tokens = shade::lexer("m::g;", context).tokenize();
    const auto node = shade::expression_parser::parse(expression_tokens, 0, expression_tokens.size() - 1, shade::host_type::module, program.get_global_module(), context);

    ASSERT_EQ(node.type, shade::ast_node_types::function_call);
    ASSERT_NE(node.related_function_definition, nullptr);
    ASSERT_EQ(node.related_function_definition, program.get_function_definition("m::g"));
}

TEST(expression_parser, string_with_the_text_of_a_symbol) {
    for (const auto * text : {"=", ";", "(", ")", "+", "}", "\\\"", "1", "true", "::"}) {
        SCOPED_TRACE(text);
        shade::compile_context context;
        const auto source = shade::cstring("\"") + text + "\";";
        const auto tokens = shade::lexer(source, context).tokenize();

        auto & program = context.get_program_structure();
        const auto node = shade::expression_parser::parse(tokens, 0, tokens.size() - 1, shade::host_type::module, program.get_global_module(), context);

        EXPECT_TRUE(context.get_errors().empty());
        ASSERT_EQ(node.type, shade::ast_node_types::constant_value);
        EXPECT_EQ(node.value, tokens[1].text);
        EXPECT_EQ(node.related_type, program.get_type_definition("string"));
    }
}

TEST(expression_parser, character_is_distinguished_from_number) {
    shade::compile_context context;
    const auto tokens = shade::lexer("\"a\" + 'b';", context).tokenize();

    auto & program = context.get_program_structure();
    const auto node = shade::expression_parser::parse(tokens, 0, tokens.size() - 1, shade::host_type::module, program.get_global_module(), context);

    ASSERT_EQ(node.type, shade::ast_node_types::operation);
    ASSERT_EQ(node.get_child_node_count(), 2);
    ASSERT_EQ(node.get_child_node(0).token->kind, shade::token_kind::string);
    ASSERT_EQ(node.get_child_node(1).token->kind, shade::token_kind::character);
}
