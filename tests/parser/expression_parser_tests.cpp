//
// Created by Laurens Ruijtenberg on 06/11/2026.
//

#include <utility>
#include <vector>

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

static shade::ast_node parse_in_global_module(const char * expression, const std::vector<shade::language_token> & tokens, shade::compile_context & context) {
    SCOPED_TRACE(expression);
    auto * global_module = context.get_program_structure().get_global_module();
    return shade::expression_parser::parse(tokens, 0, tokens.size() - 1, shade::host_type::module, global_module, context);
}

static void register_functions(const char * source, shade::compile_context & context) {
    const auto tokens = shade::lexer(source, context).tokenize();
    auto parser = shade::parser(context, tokens);
    parser.first_mapping_pass();
    parser.second_parsing_pass();
}

TEST(expression_parser, function_call_arguments) {
    const std::vector<std::pair<const char *, std::vector<const char *>>> calls = {
        {"g();", {}},
        {"g(1);", {"1"}},
        {"g(1, 2, 3);", {"1", "2", "3"}},
        {"g(1 + 2, \",\", \")\");", {"+", ",", ")"}}
    };

    for (const auto & [expression, expected_values] : calls) {
        SCOPED_TRACE(expression);
        shade::compile_context context;
        register_functions("func g() { }", context);
        const auto error_count = context.get_errors().size();

        const auto tokens = shade::lexer(expression, context).tokenize();
        const auto node = parse_in_global_module(expression, tokens, context);

        EXPECT_EQ(context.get_errors().size(), error_count);
        ASSERT_EQ(node.type, shade::ast_node_types::function_call);
        EXPECT_EQ(node.value, "g");
        ASSERT_EQ(node.get_argument_node_count(), expected_values.size());
        for (size_t index = 0; index < expected_values.size(); ++index) {
            EXPECT_EQ(node.get_argument_node(index).value, expected_values[index]);
        }
    }
}

TEST(expression_parser, function_call_as_operand) {
    shade::compile_context context;
    register_functions("func g() { }", context);
    const auto error_count = context.get_errors().size();

    const auto tokens = shade::lexer("g(1) + 2;", context).tokenize();
    const auto node = parse_in_global_module("g(1) + 2;", tokens, context);

    ASSERT_EQ(context.get_errors().size(), error_count);
    ASSERT_EQ(node.type, shade::ast_node_types::operation);
    ASSERT_EQ(node.get_child_node(0).type, shade::ast_node_types::function_call);
    ASSERT_EQ(node.get_child_node(1).value, "2");
}

TEST(expression_parser, invalid_function_call_arguments) {
    for (const auto * expression : {"g(,);", "g(1,);", "g(,1);", "g(1,,2);", "g(1;", "g("}) {
        SCOPED_TRACE(expression);
        shade::compile_context context;
        register_functions("func g() { }", context);
        const auto error_count = context.get_errors().size();

        const auto tokens = shade::lexer(expression, context).tokenize();
        parse_in_global_module(expression, tokens, context);

        EXPECT_GT(context.get_errors().size(), error_count);
    }
}

TEST(expression_parser, function_call_in_function) {
    shade::compile_context context;
    const auto tokens = shade::lexer(R"(
        module m {
            func g() { }
        }
        func g(i32 a) { }
        func f() { g(1); m::g(); }
    )", context).tokenize();
    auto parser = shade::parser(context, tokens);
    parser.first_mapping_pass();
    parser.second_parsing_pass();

    auto & program = context.get_program_structure();
    const auto * function = program.get_function_definition("f");
    ASSERT_NE(function, nullptr);
    ASSERT_NE(function->ast, nullptr);
    ASSERT_EQ(function->ast->size(), 2);
    ASSERT_EQ(function->ast->at(0).related_function_definition, program.get_function_definition("g"));
    ASSERT_EQ(function->ast->at(0).get_argument_node_count(), 1);
    ASSERT_EQ(function->ast->at(1).related_function_definition, program.get_function_definition("m::g"));
    ASSERT_EQ(function->ast->at(1).get_argument_node_count(), 0);
}
