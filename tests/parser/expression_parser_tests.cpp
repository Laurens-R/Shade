//
// Created by Laurens Ruijtenberg on 06/11/2026.
//

#include <cstddef>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/ast/ast_node.hpp>
#include <compiler/compile_context.hpp>
#include <compiler/lexer/language_token.hpp>
#include <compiler/lexer/lexer.hpp>
#include <compiler/lexer/token_kind.hpp>
#include <compiler/meta/function_definition.hpp>
#include <compiler/meta/program_structure.hpp>
#include <compiler/meta/type_expression.hpp>
#include <compiler/parser/parser.hpp>
#include <compiler/parser/parsing/expression_parser.hpp>
#include <compiler/parser/parsing/host_type.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

static shade::ast_node parse_in_global_module(const std::vector<shade::language_token> &tokens, shade::compile_context &context) {
    auto *global_module = context.get_program_structure().get_global_module();
    return shade::expression_parser::parse(tokens, 0, tokens.size() - 1, shade::host_type::module, global_module, context);
}

TEST(expression_parser, basic_parser) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        10 * 20 / 12;
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    const auto node = parse_in_global_module(tokens, context);

    ASSERT_EQ(node.type, shade::ast_node_types::operation);
    ASSERT_EQ(node.value, "/");
    ASSERT_EQ(node.get_child_node_count(), 2);
    ASSERT_EQ(node.get_child_node(0).get_child_node_count(), 2);
    ASSERT_EQ(node.get_child_node(0).type, shade::ast_node_types::operation);
    ASSERT_EQ(node.get_child_node(0).value, "*");
    ASSERT_EQ(node.get_child_node(0).get_child_node(0).type, shade::ast_node_types::constant_value);
    ASSERT_EQ(node.get_child_node(0).get_child_node(0).value, "10");
    ASSERT_EQ(node.get_child_node(0).get_child_node(1).type, shade::ast_node_types::constant_value);
    ASSERT_EQ(node.get_child_node(0).get_child_node(1).value, "20");
    ASSERT_EQ(node.get_child_node(1).type, shade::ast_node_types::constant_value);
    ASSERT_EQ(node.get_child_node(1).value, "12");
}

TEST(expression_parser, function_in_module) {
    shade::compile_context context;
    const auto tokens = shade::lexer("module m { func g() { } }", context).tokenize();
    auto parser = shade::parser(context, tokens);
    parser.first_mapping_pass();
    parser.second_parsing_pass();

    const auto &program = context.get_program_structure();
    const auto expression_tokens = shade::lexer("m::g;", context).tokenize();
    const auto node = parse_in_global_module(expression_tokens, context);

    ASSERT_EQ(node.type, shade::ast_node_types::function_call);
    ASSERT_NE(node.related_function_definition, nullptr);
    ASSERT_EQ(node.related_function_definition, program.get_function_definition("m::g"));
}

TEST(expression_parser, string_with_the_text_of_a_symbol) {
    for (const std::string_view text : {"=", ";", "(", ")", "+", "}", "\\\"", "1", "true", "::"}) {
        SCOPED_TRACE(text);
        shade::compile_context context;
        const auto source = shade::cstring("\"") + text + "\";";
        const auto tokens = shade::lexer(source, context).tokenize();

        const auto &program = context.get_program_structure();
        const auto node = parse_in_global_module(tokens, context);

        EXPECT_TRUE(context.get_errors().empty());
        ASSERT_EQ(node.type, shade::ast_node_types::constant_value);
        EXPECT_EQ(node.value, tokens[1].text);
        EXPECT_EQ(node.related_type, program.get_type_definition("string"));
    }
}

TEST(expression_parser, character_is_distinguished_from_number) {
    shade::compile_context context;
    const auto tokens = shade::lexer("\"a\" + 'b';", context).tokenize();
    const auto node = parse_in_global_module(tokens, context);

    ASSERT_EQ(node.type, shade::ast_node_types::operation);
    ASSERT_EQ(node.get_child_node_count(), 2);
    ASSERT_EQ(node.get_child_node(0).token->kind, shade::token_kind::string);
    ASSERT_EQ(node.get_child_node(1).token->kind, shade::token_kind::character);
    EXPECT_EQ(describe_node(node), "(+ \"a\" 98)");
}

static void register_functions(const std::string_view source, shade::compile_context &context) {
    const auto tokens = shade::lexer(source, context).tokenize();
    auto parser = shade::parser(context, tokens);
    parser.first_mapping_pass();
    parser.second_parsing_pass();
}

TEST(expression_parser, function_call_arguments) {
    const std::vector<std::pair<std::string_view, std::string_view>> calls = {
        {"g();", "g[]"},
        {"g(1);", "g[1]"},
        {"g(1, 2, 3);", "g[1 2 3]"},
        {"g(1 + 2, \",\", \")\");", "g[(+ 1 2) \",\" \")\"]"}
    };

    for (const auto &[expression, expected] : calls) {
        SCOPED_TRACE(expression);
        shade::compile_context context;
        register_functions("func g() { }", context);
        const auto error_count = context.get_errors().size();

        const auto tokens = shade::lexer(expression, context).tokenize();
        const auto node = parse_in_global_module(tokens, context);

        EXPECT_EQ(context.get_errors().size(), error_count);
        ASSERT_EQ(node.type, shade::ast_node_types::function_call);
        EXPECT_EQ(describe_node(node), expected);
    }
}

TEST(expression_parser, function_call_as_operand) {
    shade::compile_context context;
    register_functions("func g() -> i32 { }", context);
    const auto error_count = context.get_errors().size();

    const auto tokens = shade::lexer("g(1) + 2;", context).tokenize();
    const auto node = parse_in_global_module(tokens, context);

    ASSERT_EQ(context.get_errors().size(), error_count);
    ASSERT_EQ(node.type, shade::ast_node_types::operation);
    ASSERT_EQ(node.get_child_node(0).type, shade::ast_node_types::function_call);
    ASSERT_EQ(node.get_child_node(1).value, "2");
    EXPECT_EQ(describe_node(node), "(+ g[1] 2)");
}

TEST(expression_parser, invalid_function_call_arguments) {
    for (const std::string_view expression : {"g(,);", "g(1,);", "g(,1);", "g(1,,2);", "g(1;", "g("}) {
        SCOPED_TRACE(expression);
        shade::compile_context context;
        register_functions("func g() { }", context);
        const auto error_count = context.get_errors().size();

        const auto tokens = shade::lexer(expression, context).tokenize();
        const auto node = parse_in_global_module(tokens, context);

        EXPECT_GT(context.get_errors().size(), error_count);
        EXPECT_EQ(describe_node(node), "<error>");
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
    )",
        context)
                            .tokenize();
    auto parser = shade::parser(context, tokens);
    parser.first_mapping_pass();
    parser.second_parsing_pass();

    const auto &program = context.get_program_structure();
    const auto *function = program.get_function_definition("f");
    ASSERT_NE(function, nullptr);
    ASSERT_NE(function->ast, nullptr);
    ASSERT_EQ(function->ast->size(), 2);
    ASSERT_EQ(function->ast->at(0).related_function_definition, program.get_function_definition("g"));
    ASSERT_EQ(function->ast->at(0).get_argument_node_count(), 1);
    ASSERT_EQ(function->ast->at(1).related_function_definition, program.get_function_definition("m::g"));
    ASSERT_EQ(function->ast->at(1).get_argument_node_count(), 0);
    EXPECT_EQ(describe_function(function), "g[1] g[]");
}

/// The source text of a function `f` with the statement in it. The statement can use the numbers a, b, c and d, the references r and t, and the functions g and h.
static shade::cstring in_function(const std::string_view statement) {
    return shade::cstring("func g(i32 x, i32 y) -> i32 { } func h() -> i32 { } func f(i32 a, i32 b, i32 c, i32 d, ref i32 r, ref i32 t) { ") + statement + " }";
}

/// Every statement must be parsed without errors, and give the expected AST.
static void expect_statements(const std::vector<std::pair<std::string_view, std::string_view>> &statements) {
    for (const auto &[statement, expected] : statements) {
        SCOPED_TRACE(statement);
        parsed_source source(in_function(statement));
        ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
        EXPECT_EQ(describe_node(source.get_function("f")->ast->at(0)), expected);
    }
}

TEST(expression_parser, precedence) {
    const std::vector<std::pair<std::string_view, std::string_view>> expressions = {
        {"a - b - c;", "(- (- a b) c)"},
        {"a + b * c;", "(+ a (* b c))"},
        {"a * b % c / d;", "(/ (% (* a b) c) d)"},
        {"a << b + c;", "(<< a (+ b c))"},
        {"a << b >> c;", "(>> (<< a b) c)"},
        {"a & b << c;", "(& a (<< b c))"},
        {"a ^ b & c;", "(^ a (& b c))"},
        {"a | b ^ c;", "(| a (^ b c))"},
        {"a & b == c;", "(== (& a b) c)"},
        {"a == b | c;", "(== a (| b c))"},
        {"a < b && c >= d;", "(&& (< a b) (>= c d))"},
        {"a || b && c;", "(|| bool(a) (&& bool(b) bool(c)))"},
        {"a != b;", "(!= a b)"},
        {"a <= b;", "(<= a b)"},
        {"r :== t;", "(:== r t)"},
        {"r !== t;", "(!== r t)"},
        {"a - b + c;", "(+ (- a b) c)"},
        {"a + b - c;", "(- (+ a b) c)"},
        {"a << b - c;", "(<< a (- b c))"},
        {"a * b + c;", "(+ (* a b) c)"},
        {"a + b << c;", "(<< (+ a b) c)"},
        {"a >> b << c;", "(<< (>> a b) c)"},
        {"a / b * c;", "(* (/ a b) c)"},
        {"a % b * c;", "(* (% a b) c)"},
        {"a & b & c;", "(& (& a b) c)"},
        {"a ^ b ^ c;", "(^ (^ a b) c)"},
        {"a | b | c;", "(| (| a b) c)"},
        {"a && b && c;", "(&& (&& bool(a) bool(b)) bool(c))"},
        {"a || b || c;", "(|| (|| bool(a) bool(b)) bool(c))"},
        {"a && b || c;", "(|| (&& bool(a) bool(b)) bool(c))"},
        {"a = b || c;", "(= a (|| bool(b) bool(c)))"},
        {"a || b && c == d | a ^ b & c << d + a * -b;", "(|| bool(a) (&& bool(b) (== c (| d (^ a (& b (<< c (+ d (* a (- b))))))))))"}
    };

    expect_statements(expressions);
}

TEST(expression_parser, parentheses) {
    const std::vector<std::pair<std::string_view, std::string_view>> expressions = {
        {"(a);", "a"},
        {"((1));", "1"},
        {"(a + b) * c;", "(* (+ a b) c)"},
        {"a * (b + c);", "(* a (+ b c))"},
        {"(a - (b - c)) - d;", "(- (- a (- b c)) d)"},
        {"(a < b) == c;", "(== i32((< a b)) c)"},
        {"(a) + (b);", "(+ a b)"},
        {"g((1), (a + b) * c);", "g[1 (* (+ a b) c)]"}
    };

    expect_statements(expressions);
}

TEST(expression_parser, unary_operators) {
    const std::vector<std::pair<std::string_view, std::string_view>> expressions = {
        {"-20;", "(- 20)"},
        {"a - -b;", "(- a (- b))"},
        {"a * -b + c;", "(+ (* a (- b)) c)"},
        {"-a * b;", "(* (- a) b)"},
        {"-(a + b);", "(- (+ a b))"},
        {"!a && !b;", "(&& (! bool(a)) (! bool(b)))"},
        {"!!a;", "(! (! bool(a)))"},
        {"~a & b;", "(& (~ a) b)"},
        {"a = -1;", "(= a (- 1))"},
        {"g(-a, !b);", "g[(- a) (! bool(b))]"}
    };

    expect_statements(expressions);

    parsed_source source(in_function("-a; a - b;"));
    EXPECT_TRUE(source.get_function("f")->ast->at(0).is_unary_operation);
    EXPECT_FALSE(source.get_function("f")->ast->at(1).is_unary_operation);
}

TEST(expression_parser, names_in_arguments) {
    parsed_source source(in_function("g(a, h() + g(b, 1));"));
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    EXPECT_EQ(describe_node(source.get_function("f")->ast->at(0)), "g[a (+ h[] g[b 1])]");
}

TEST(expression_parser, invalid_expressions) {
    for (const std::string_view expression : {
        "a < b < c;", "a < b == c;", "a == b + 1 != c;", "a +;", "+ a;", "* a;", "a + * b;", "a ! b;", "a -;", "-;", "*;",
        "a b;", "1 2;", "1 2 +;", "(a b);", "(a) (b);", "g(1 2, 3);", "();", "a + ();", "(a;", "a);", "a < < b;", "a > > b;",
        "unknown;", "unknown + 1;", "unknown(1);", "g(unknown, 1);", "(unknown);",
        "(a = 5);", "g(a = 5, 1);", "a = (b = 1);", "a = b = 1;", "null = 1;", "null null;", "null();", "= 1;", "a =;", "unknown = 1;", "5 = 1;", "a + b = 1;", "a[0] = 1;", "a.b = 1;"
    }) {
        SCOPED_TRACE(expression);
        parsed_source source(in_function(expression));
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
        ASSERT_NE(source.get_function("f"), nullptr);
        ASSERT_NE(source.get_function("f")->ast, nullptr);
        ASSERT_FALSE(source.get_function("f")->ast->empty());
        EXPECT_EQ(source.get_function("f")->ast->at(0).node_state, shade::ast_node_state::compiler_error);
    }
}

TEST(expression_parser, default_types_of_literals) {
    const std::vector<std::pair<std::string_view, std::string_view>> literals = {
        {"10;", "i64"}, {"0xFF;", "i64"}, {"0b101;", "i64"}, {"'c';", "char"}, {"0;", "i64"}, {"1.5;", "f64"}, {"2e8;", "f64"},
        {"true;", "bool"}, {"False;", "bool"}, {"\"\";", "string"}, {"\"1\";", "string"}
    };

    for (const auto &[literal, expected_type] : literals) {
        SCOPED_TRACE(literal);
        parsed_source source(in_function(literal));
        ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
        const auto &node = source.get_function("f")->ast->at(0);
        ASSERT_EQ(node.type, shade::ast_node_types::constant_value);
        EXPECT_EQ(node.related_type, source.context.get_program_structure().get_type_definition(expected_type));
    }
}

TEST(expression_parser, variable_declaration) {
    parsed_source source("module m { struct point { } func make() -> point { } func f() { i32 count = 1 + 2; const ref point p := null; m::point q = make(); count = 3; } }");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    const auto &program = source.context.get_program_structure();
    const auto *function = source.get_function("m::f");
    ASSERT_EQ(function->variables.size(), 3);
    EXPECT_EQ(function->variables[0].name, "count");
    EXPECT_EQ(function->variables[0].type_declaration.type, program.get_type_definition("i32"));
    EXPECT_EQ(function->variables[1].name, "p");
    EXPECT_EQ(function->variables[1].type_declaration.type, program.get_type_definition("m::point"));
    EXPECT_TRUE(function->variables[1].type_declaration.is_const);
    EXPECT_TRUE(function->variables[1].type_declaration.is_ref);
    EXPECT_EQ(function->variables[2].type_declaration.type, program.get_type_definition("m::point"));

    ASSERT_EQ(function->ast->size(), 4);
    EXPECT_EQ(describe_function(function), "(define count (= count (+ 1 2))) (define p (:= p null)) (define q (= q make[])) (= count 3)");
    const auto &declaration = function->ast->at(0);
    EXPECT_EQ(declaration.type, shade::ast_node_types::variable_definition);

    const auto &initialization = declaration.get_child_node(0);
    EXPECT_EQ(initialization.type, shade::ast_node_types::assignment);
    ASSERT_NE(initialization.token, nullptr);
    EXPECT_EQ(initialization.token->text, "=");
    EXPECT_EQ(initialization.get_child_node(0).type, shade::ast_node_types::variable_reference);

    //the type stays available, also after other variables have been added.
    const shade::ast_node &target = initialization.get_child_node(0);

    for (const auto *node : {&declaration, &target}) {
        ASSERT_NE(node->token, nullptr);
        EXPECT_EQ(node->token->text, "count");
        EXPECT_EQ(node->related_type, program.get_type_definition("i32"));
        EXPECT_EQ(node->related_type_expression, &function->variables[0].type_declaration);
    }
}

TEST(expression_parser, variable_declaration_without_initial_value) {
    parsed_source source(in_function("i32 count; const ref string[4] texts; count = a;"));
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    const auto *function = source.get_function("f");
    ASSERT_EQ(function->variables.size(), 2);
    EXPECT_EQ(function->variables[1].name, "texts");
    EXPECT_EQ(describe_type(function->variables[1].type_declaration), "const ref string[4]");

    ASSERT_EQ(function->ast->size(), 3);
    const auto &declaration = function->ast->at(0);
    EXPECT_EQ(declaration.type, shade::ast_node_types::variable_definition);
    EXPECT_EQ(declaration.value, "count");
    EXPECT_EQ(declaration.token->text, "count");
    EXPECT_EQ(declaration.get_child_node_count(), 0);
    EXPECT_EQ(declaration.related_type, source.context.get_program_structure().get_type_definition("i32"));
    EXPECT_EQ(declaration.related_type_expression, &function->variables[0].type_declaration);
    EXPECT_EQ(describe_function(function), "(define count) (define texts) (= count a)");
}

TEST(expression_parser, declaration_with_every_kind_of_type) {
    const std::vector<std::string_view> types = {"i32[3][]", "ref func(i32) -> i32", "owned ref func()", "pair<i32, box<i32>>", "const ref box<i32[4]>[2]", "ref func() -> i32[]"};

    for (const std::string_view type : types) {
        SCOPED_TRACE(type);
        parsed_source source(shade::cstring("struct box<T> { } struct pair<K, V> { } func f() { ") + type + " a; " + type + " b <- null; }");
        ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

        const auto *function = source.get_function("f");
        ASSERT_EQ(function->variables.size(), 2);
        EXPECT_EQ(describe_type(function->variables[0].type_declaration), type);
        EXPECT_EQ(describe_type(function->variables[1].type_declaration), type);
        EXPECT_EQ(describe_function(function), "(define a) (define b (<- b null))");
    }

    for (const std::string_view statement : {"box a;", "box<i32, i32> a = null;", "func() a;", "i32[limit] a;", "ref func(i32 x) a;"}) {
        SCOPED_TRACE(statement);
        parsed_source source(shade::cstring("struct box<T> { } func f() { ") + statement + " }");
        EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
        EXPECT_EQ(describe_function(source.get_function("f")), "<error>");
    }
}

TEST(expression_parser, null) {
    const std::vector<std::pair<std::string_view, std::string_view>> statements = {
        {"a = null;", "(= a null)"},
        {"string s = null;", "(define s (= s null))"},
        {"r !== null && t :== null;", "(&& (!== r null) (:== t null))"}, {"r := null;", "(:= r null)"},
        {"g(null, (null));", "g[null null]"}
    };

    expect_statements(statements);

    //the string "null" is an ordinary constant
    parsed_source source(in_function("null; \"null\";"));
    const auto &nodes = *source.get_function("f")->ast;
    EXPECT_EQ(nodes[0].type, shade::ast_node_types::null_value);
    EXPECT_EQ(nodes[0].related_type, nullptr);
    EXPECT_EQ(nodes[1].type, shade::ast_node_types::constant_value);
}

/// The error for a declaration with `=` at the given position.
static std::string wrong_operator(const std::string_view position, const std::string &type) {
    if (type.starts_with("owned") && type.ends_with("[]")) {
        return std::string(position) + " The type `" + type + "` needs `:=` for `null`, a list and a new array, and `<-` for every other value.\n";
    }

    if (type.starts_with("owned")) {
        return std::string(position) + " The type `" + type + "` needs `:=` for `null` and `new`, and `<-` for every other value.\n";
    }

    return std::string(position) + " A declaration with the type `" + type + "` needs an address. Use `:=` instead of `=`.\n";
}

//see /docs/language/types/references.md#assigning-to-references
TEST(expression_parser, reference_declared_with_a_value) {
    for (const std::string type : {"ref i32", "const ref i32", "ptr i32", "const ptr i32", "owned ref i32", "i32[]", "ptr i32[]", "owned i32[]", "owned const i32[]", "owned ref i32[]", "owned (ref i32)[]", "ref func() -> i32", "owned ref func()"}) {
        SCOPED_TRACE(type);
        const std::string position = "2:" + std::to_string(type.length() + 11);

        //the variable still exists, so using it gives no more errors
        parsed_source source(("func f() {\n" + type + " declared = x; declared; declared; }\ni32 x;").c_str());
        EXPECT_EQ(source.describe_errors(), wrong_operator(position, type));
        EXPECT_EQ(describe_function(source.get_function("f")), "<error> declared declared");
        ASSERT_EQ(source.get_function("f")->variables.size(), 1);
        EXPECT_EQ(describe_type(source.get_function("f")->variables[0].type_declaration), type);

        //the new reference does not refer to a value yet that could become null
        expect_errors("func f() {\n" + type + " declared = null; }", wrong_operator(position, type));

        parsed_source source_with_null(("func f() { " + type + " declared := null; " + type + " other := (null); }").c_str());
        EXPECT_EQ(source_with_null.describe_errors(), "");
        EXPECT_EQ(describe_function(source_with_null.get_function("f")), "(define declared (:= declared null)) (define other (:= other null))");
    }
}

TEST(expression_parser, every_value_needs_an_address) {
    for (const std::string_view value : {"null", "5", "x + 1", "r", "g()", "i32()", "ptr(x)"}) {
        SCOPED_TRACE(value);
        parsed_source source(("func g() -> ref i32 { return null; } func f(i32 x, ref i32 r) {\nref i32 a = " + std::string(value) + "; }").c_str());
        EXPECT_EQ(source.describe_errors(), wrong_operator("2:11", "ref i32"));
        EXPECT_EQ(describe_function(source.get_function("f")), "<error>");
    }

    //an assignment to an existing reference changes the value that it refers to
    parsed_source source("func f(ref i32 r, ptr i32 p) { r = 5; p = r; i32 a = r; string s = \"a\"; i32[] b := c; } i32[] c;");
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("f")), "(= r 5) (= p r) (define a (= a r)) (define s (= s \"a\")) (define b (:= b c))");

    //one mistake gives one error
    expect_errors("func f() {\nowned i32 a = 5; }", "2:1 Invalid combination of type modifiers.\n");
    expect_errors("func f() {\nref i32 a = unknown; }", "2:13 Could not parse expression. Unknown token found.\n");
}

TEST(expression_parser, reference_declared_with_a_value_in_a_for_loop) {
    parsed_source source("func f(i32 x) {\nfor (ref i32 r = x; r < 5; r = r + 1) { r; } }");
    EXPECT_EQ(source.describe_errors(), wrong_operator("2:16", "ref i32"));
    EXPECT_EQ(describe_function(source.get_function("f")), "<error>");

    parsed_source source_with_null("func f(i32 x) { for (ref i32 r := null; x < 5; x = x + 1) { r; } }");
    EXPECT_EQ(source_with_null.describe_errors(), "");
    EXPECT_EQ(describe_function(source_with_null.get_function("f")), "(for (define r (:= r null)) (< x 5) (= x (+ x 1)) {r})");
}

TEST(expression_parser, invalid_variable_declaration) {
    for (const std::string_view declaration : {
        "i32 5 = 1;", "i32 if = 1;", "i32 this = 1;", "i32 length = 1;", "i32 u8 = 1;", "i32 TRUE = 1;", "i32 + = 1;",
        "i32 e f = 1;", "i32 = 1;", "i32 e =;", "unknown e = 1;", "owned i32 e = 1;", "i32[0] e = 1;",
        "i32 5;", "i32 if;", "i32;", "i32 e f;", "i32 e, f;", "i32 e + 1;", "i32 e += 1;", "unknown e;", "owned i32 e;", "i32[0] e;", "i32 null;", "i32 null = 1;"
    }) {
        SCOPED_TRACE(declaration);
        parsed_source source(in_function(declaration));
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
        EXPECT_EQ(describe_function(source.get_function("f")), "<error>");
    }

    //a variable with an invalid type still exists, so using it is not a second error.
    parsed_source source(in_function("owned i32 e = 1; e = 2;"));
    EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
    EXPECT_EQ(describe_function(source.get_function("f")), "<error> (= e 2)");
}

TEST(expression_parser, variable_of_module_is_found_in_function) {
    parsed_source source("module m { func f(i32 a) { } module n { func f() { } } }");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    auto *module = source.context.get_program_structure().get_module_definition("m");

    const auto declaration = shade::lexer("i32 count = 1;", source.context).tokenize();
    const auto declaration_node = shade::expression_parser::parse(declaration, 0, declaration.size() - 1, shade::host_type::module, module, source.context);
    EXPECT_EQ(describe_node(declaration_node), "(define count (= count 1))");

    for (const std::string_view path : {"m::f", "m::n::f"}) {
        for (const std::string_view expression : {"count + 1;", "m::count + 1;", "::m::count + 1;"}) {
            SCOPED_TRACE(expression);
            const auto tokens = shade::lexer(expression, source.context).tokenize();
            const auto node = shade::expression_parser::parse(tokens, 0, tokens.size() - 1, shade::host_type::function, source.get_function(path), source.context);
            EXPECT_EQ(describe_node(node), "(+ count 1)");
        }
    }

    EXPECT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
}

//see /docs/compiler/parser/expressions.md#1-declaration-or-assignment
TEST(expression_parser, wrong_declarations_give_the_same_error_everywhere) {
    const std::string invalid_name = "Invalid name. Expected an identifier.";
    const std::string after_name = "Unexpected token after the name. Only `=`, `:=` or `<-` with a value can follow it.";
    const std::string after_parameter_name = "Unexpected token after the name. Only `=` or `:=` with a value can follow it.";

    for (const auto &[declaration, column, message] : std::vector<std::tuple<std::string, size_t, std::string>>{
        {"i32 if", 5, invalid_name}, {"i32 if = 1", 5, invalid_name}, {"i32 5", 5, invalid_name}, {"i32 true = 1", 5, invalid_name}, {"const ref i32[2] null = null", 18, invalid_name}, {"i32 + = 1", 5, invalid_name},
        {"i32 x y", 7, after_name}, {"i32 x y = 1", 7, after_name}, {"i32 x 5", 7, after_name}, {"i32 x + 1", 7, after_name}, {"i32 x[2]", 6, after_name}, {"i32 x[2] = 1", 6, after_name}, {"i32 x += 1", 7, after_name}, {"i32 x -= 1", 7, after_name}, {"ref m::p x y", 12, after_name}
    }) {
        for (const auto &[before, after] : std::vector<std::pair<std::string, std::string>>{
            {"func f() { ", "; }"}, {"", ";"}, {"if (1) { ", "; }"}, {"struct s { ", "; }"}, {"func f(", ") { }"}, {"struct s { func f(", ") { } }"}
        }) {
            const auto code = before + declaration + after;
            SCOPED_TRACE(code);
            const bool is_parameter = before.ends_with("(") && message == after_name;
            expect_errors("module m { struct p { } }\n" + code, "2:" + std::to_string(before.length() + column) + " " + (is_parameter ? after_parameter_name : message) + "\n");
        }
    }
}
