//
// Created by Laurens Ruijtenberg on 25/10/2026.
//

#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <shared/utils/cstring.hpp>
#include <compiler/lexer/lexer.hpp>
#include <compiler/parser/parser.hpp>
#include <compiler/parser/scanning/parser_range_keys.hpp>
#include <compiler/parser/parsing/functionparser.hpp>
#include <compiler/meta/function_definition.hpp>
#include <compiler/ast/ast_node.hpp>

#include "parsed_source.hpp"

TEST(function_parser, basic_parser) {
    shade::compile_context context;
    constexpr const char * source = R"(
        func a() {
        }
    )";

    auto lex = shade::lexer(source, context);
    const auto tokens = lex.tokenize();

    ASSERT_EQ(tokens.size(), 6);

    auto parse = shade::parser(context, tokens);
    auto parse_map = parse.first_mapping_pass();
    parse.second_parsing_pass();

    auto & program = context.get_program_structure();
    auto function_def = program.get_function_definition("a");

    ASSERT_NE(function_def, nullptr);
    ASSERT_EQ(function_def->name, "a");
    ASSERT_EQ(function_def->arguments.size(), 0);
    ASSERT_EQ(function_def->return_type.is_void(), true);
    EXPECT_EQ(describe_function(function_def), "");
}

TEST(function_parser, basic_return) {
    shade::compile_context context;
    constexpr const char * source = R"(
        func a() -> bool {
            return true;
        }
    )";

    auto lex = shade::lexer(source, context);
    const auto tokens = lex.tokenize();
    auto parse = shade::parser(context, tokens);
    auto parse_map = parse.first_mapping_pass();
    parse.second_parsing_pass();

    auto & program = context.get_program_structure();
    auto function_def = program.get_function_definition("a");
    bool fp_result = shade::function_parser::parse(tokens, parse_map.front(), context, *function_def);

    ASSERT_TRUE(fp_result);
    ASSERT_NE(function_def, nullptr);
    ASSERT_EQ(function_def->name, "a");
    ASSERT_EQ(function_def->arguments.size(), 0);
    ASSERT_EQ(function_def->return_type.is_void(), false);
    ASSERT_EQ(function_def->return_type.is_ref, false);
    ASSERT_EQ(function_def->return_type.is_array, false);
    ASSERT_EQ(function_def->return_type.is_const, false);
    ASSERT_EQ(function_def->return_type.is_dynamic_array, false);
    ASSERT_EQ(function_def->return_type.is_owned, false);
    ASSERT_EQ(function_def->return_type.is_ptr, false);
    ASSERT_EQ(function_def->return_type.fixed_array_size, 0);
    ASSERT_EQ(function_def->has_return_type, true);
    ASSERT_NE(function_def->return_type.type, nullptr);
    ASSERT_EQ(function_def->return_type.type->is_primitive, true);
    ASSERT_EQ(function_def->return_type.type->primitive_type, shade::primitive_types::boolean);
}

TEST(function_parser, basic_params) {
    shade::compile_context context;
    constexpr const char * source = R"(
        func a(i32 b, i32 c) -> bool {
            return true;
        }
    )";

    auto lex = shade::lexer(source, context);
    const auto tokens = lex.tokenize();

    ASSERT_EQ(tokens.size(), 16);

    auto parse = shade::parser(context, tokens);
    auto parse_map = parse.first_mapping_pass();
    parse.second_parsing_pass();

    auto & program = context.get_program_structure();
    auto function_def = program.get_function_definition("a");
    bool fp_result = shade::function_parser::parse(tokens, parse_map.front(), context, *function_def);

    ASSERT_TRUE(fp_result);

    ASSERT_EQ(function_def->arguments.size(), 2);
    ASSERT_EQ(function_def->arguments[0].name, "b");
    ASSERT_EQ(function_def->arguments[1].name, "c");
    ASSERT_EQ(function_def->arguments[0].type.type->primitive_type, shade::primitive_types::i32);
    ASSERT_EQ(function_def->arguments[1].type.type->primitive_type, shade::primitive_types::i32);
    ASSERT_EQ(function_def->has_return_type, true);
    ASSERT_EQ(function_def->return_type.type->primitive_type, shade::primitive_types::boolean);
}

TEST(function_parser, basic_param_fault) {
    shade::compile_context context;
    constexpr const char * source = R"(
        func a(,) -> bool {
            return true;
        }
    )";

    auto lex = shade::lexer(source, context);
    const auto tokens = lex.tokenize();
    auto parse = shade::parser(context, tokens);
    auto parse_map = parse.first_mapping_pass();
    parse.second_parsing_pass();

    auto & program = context.get_program_structure();
    auto function_def = program.get_function_definition("a");
    bool fp_result = shade::function_parser::parse(tokens, parse_map.front(), context, *function_def);

    ASSERT_FALSE(fp_result);
    EXPECT_EQ(describe_function(function_def), "<no body>");
}

/// Disabled until the parser supports `return`, see /agent/implementation-gaps.md.
TEST(function_parser, DISABLED_return_statement) {
    const std::vector<std::pair<const char *, const char *>> functions = {
        {"func f() -> bool { return true; }", "(return true)"},
        {"func f(i32 a, i32 b) -> i32 { return a + b * 2; }", "(return (+ a (* b 2)))"},
        {"func f() { return; }", "return"}
    };

    for (const auto & [function, expected] : functions) {
        SCOPED_TRACE(function);
        parsed_source source(function);
        ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
        EXPECT_EQ(describe_function(source.get_function("f")), expected);
        EXPECT_EQ(source.get_function("f")->ast->at(0).type, shade::ast_node_types::return_statement);
    }
}

TEST(function_parser, declaration_order_does_not_matter) {
    parsed_source source(R"(
        func first(late a) -> m::later { second(1); m::third(); }
        func second(i32 a) { first(a); }
        struct late { }
        module m {
            func third() { second(1); }
            struct later { }
        }
    )");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    auto & program = source.context.get_program_structure();
    const auto * first = source.get_function("first");
    EXPECT_EQ(first->arguments[0].type.type, program.get_type_definition("late"));
    EXPECT_EQ(first->return_type.type, program.get_type_definition("m::later"));
    EXPECT_EQ(first->ast->at(0).related_function_definition, source.get_function("second"));
    EXPECT_EQ(first->ast->at(1).related_function_definition, source.get_function("m::third"));
    EXPECT_EQ(describe_function(first), "second[1] third[]");
    EXPECT_EQ(describe_function(source.get_function("second")), "first[a]");
    EXPECT_EQ(describe_function(source.get_function("m::third")), "second[1]");
}

TEST(function_parser, names_in_module) {
    parsed_source source(R"(
        struct outside { }
        struct hidden { }
        module m {
            struct a { }
            struct hidden { }
            func g() { }
            module n {
                func f(a x, i32 y, const ref outside z, hidden u, ::hidden v) -> a { g(); f2(); }
                func f2() { }
            }
        }
    )");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    auto & program = source.context.get_program_structure();
    const auto * function = source.get_function("m::n::f");
    ASSERT_EQ(function->arguments.size(), 5);
    EXPECT_EQ(function->arguments[0].type.type, program.get_type_definition("m::a"));
    EXPECT_EQ(function->arguments[1].type.type, program.get_type_definition("i32"));
    EXPECT_EQ(function->arguments[2].type.type, program.get_type_definition("outside"));
    EXPECT_EQ(function->arguments[3].type.type, program.get_type_definition("m::hidden"));
    EXPECT_EQ(function->arguments[4].type.type, program.get_type_definition("hidden"));
    EXPECT_EQ(function->return_type.type, program.get_type_definition("m::a"));
    EXPECT_EQ(function->ast->at(0).related_function_definition, source.get_function("m::g"));
    EXPECT_EQ(function->ast->at(1).related_function_definition, source.get_function("m::n::f2"));
    EXPECT_EQ(describe_function(function), "g[] f2[]");
}

TEST(function_parser, methods) {
    parsed_source source(R"(
        module m {
            func helper() { }
            func shared() { }
            struct c {
                func first(i32 a) -> c { second(a); helper(); shared(); }
                func second(i32 b) { i32 d = b; }
                func shared() { }
            }
        }
    )");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    auto & program = source.context.get_program_structure();
    const auto * first = source.get_function("m::c::first");
    const auto * second = source.get_function("m::c::second");
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    EXPECT_EQ(first->name, "first");
    EXPECT_EQ(first->parent_path, "m::c");
    ASSERT_EQ(first->arguments.size(), 1);
    EXPECT_EQ(first->return_type.type, program.get_type_definition("m::c"));
    ASSERT_NE(first->ast, nullptr);
    ASSERT_EQ(first->ast->size(), 3);
    EXPECT_EQ(first->ast->at(0).related_function_definition, second);
    EXPECT_EQ(first->ast->at(1).related_function_definition, source.get_function("m::helper"));
    EXPECT_EQ(first->ast->at(2).related_function_definition, source.get_function("m::c::shared"));
    ASSERT_EQ(second->variables.size(), 1);
    EXPECT_EQ(describe_function(first), "second[a] helper[] shared[]");
    EXPECT_EQ(describe_function(second), "(define d (= d b))");
}

TEST(function_parser, comma_in_generic_arguments) {
    parsed_source source("struct pair<k, v> { } func f(pair<i32, pair<i32, i32>> a, i32 b) { }");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    const auto * function = source.get_function("f");
    ASSERT_EQ(function->arguments.size(), 2);
    EXPECT_EQ(function->arguments[0].name, "a");
    EXPECT_EQ(function->arguments[1].name, "b");
    EXPECT_EQ(describe_function(function), "");
}

TEST(function_parser, invalid_signatures) {
    for (const auto * function : {
        "func f(i32) { }", "func f(i32 a,) { }", "func f(,i32 a) { }", "func f(i32 a,,i32 b) { }", "func f(i32 a, , i32 b) { }",
        "func f(i32 5) { }", "func f(i32 if) { }", "func f(i32 ,i32 b) { }", "func f(i32 a b) { }", "func f(i32 a, i32 a) { }", "func f(unknown a) { }",
        "func f(i32 a = 5) { }", "func f(owned i32 a) { }", "func f(i32 a;) { }",
        "func f() -> unknown { }", "func f() -> { }", "func f() -> i32 i32 { }", "func f() -> ref ptr i32 { }",
        "func if() { }", "func 5() { }", "func new() { }"
    }) {
        SCOPED_TRACE(function);
        parsed_source source(function);
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();

        //the body of a function with an invalid signature is not parsed.
        for (const auto * name : {"f", "if", "5", "new"}) {
            if (const auto * definition = source.get_function(name)) EXPECT_EQ(describe_function(definition), "<no body>");
        }
    }
}
