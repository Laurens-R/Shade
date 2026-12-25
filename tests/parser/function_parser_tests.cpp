//
// Created by Laurens Ruijtenberg on 25/10/2026.
//

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/ast/ast_node.hpp>
#include <compiler/compile_context.hpp>
#include <compiler/lexer/lexer.hpp>
#include <compiler/meta/function_definition.hpp>
#include <compiler/meta/program_structure.hpp>
#include <compiler/meta/type_definition.hpp>
#include <compiler/parser/parser.hpp>
#include <compiler/parser/parsing/expression_parser.hpp>
#include <compiler/parser/parsing/function_parser.hpp>
#include <compiler/parser/parsing/host_type.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

TEST(function_parser, basic_parser) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        func a() {
        }
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    ASSERT_EQ(tokens.size(), 6);

    auto parser = shade::parser(context, tokens);
    const auto parse_map = parser.first_mapping_pass();
    parser.second_parsing_pass();

    const auto &program = context.get_program_structure();
    const auto *function = program.get_function_definition("a");

    ASSERT_NE(function, nullptr);
    ASSERT_EQ(function->name, "a");
    ASSERT_EQ(function->arguments.size(), 0);
    ASSERT_EQ(function->return_type.is_void(), true);
    EXPECT_EQ(describe_function(function), "");
}

TEST(function_parser, basic_return) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        func a() -> bool {
            return true;
        }
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();
    auto parser = shade::parser(context, tokens);
    const auto parse_map = parser.first_mapping_pass();
    parser.second_parsing_pass();

    const auto &program = context.get_program_structure();
    auto *function = program.get_function_definition("a");
    const bool is_parsed = shade::function_parser::parse(tokens, parse_map.front(), context, *function);

    ASSERT_TRUE(is_parsed);
    ASSERT_NE(function, nullptr);
    ASSERT_EQ(function->name, "a");
    ASSERT_EQ(function->arguments.size(), 0);
    ASSERT_EQ(function->return_type.is_void(), false);
    ASSERT_EQ(function->return_type.is_ref, false);
    ASSERT_EQ(function->return_type.is_const, false);
    ASSERT_EQ(function->return_type.is_owned, false);
    ASSERT_EQ(function->return_type.is_ptr(), false);
    ASSERT_TRUE(function->return_type.array_parts.empty());
    ASSERT_EQ(function->has_return_type, true);
    ASSERT_NE(function->return_type.type, nullptr);
    ASSERT_EQ(function->return_type.type->is_primitive, true);
    EXPECT_EQ(describe_function(function), "(return true)");
    ASSERT_EQ(function->return_type.type->primitive_type, shade::primitive_types::boolean);
}

TEST(function_parser, basic_params) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        func a(i32 b, i32 c) -> bool {
            return true;
        }
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();

    ASSERT_EQ(tokens.size(), 16);

    auto parser = shade::parser(context, tokens);
    const auto parse_map = parser.first_mapping_pass();
    parser.second_parsing_pass();

    const auto &program = context.get_program_structure();
    auto *function = program.get_function_definition("a");
    const bool is_parsed = shade::function_parser::parse(tokens, parse_map.front(), context, *function);

    ASSERT_TRUE(is_parsed);

    ASSERT_EQ(function->arguments.size(), 2);
    ASSERT_EQ(function->arguments[0].name, "b");
    EXPECT_EQ(describe_function(function), "(return true)");
    ASSERT_EQ(function->arguments[1].name, "c");
    ASSERT_EQ(function->arguments[0].type.type->primitive_type, shade::primitive_types::i32);
    ASSERT_EQ(function->arguments[1].type.type->primitive_type, shade::primitive_types::i32);
    ASSERT_EQ(function->has_return_type, true);
    ASSERT_EQ(function->return_type.type->primitive_type, shade::primitive_types::boolean);
}

TEST(function_parser, basic_param_fault) {
    shade::compile_context context;
    constexpr std::string_view source = R"(
        func a(,) -> bool {
            return true;
        }
    )";

    auto lexer = shade::lexer(source, context);
    const auto tokens = lexer.tokenize();
    auto parser = shade::parser(context, tokens);
    const auto parse_map = parser.first_mapping_pass();
    parser.second_parsing_pass();

    const auto &program = context.get_program_structure();
    auto *function = program.get_function_definition("a");
    const bool is_parsed = shade::function_parser::parse(tokens, parse_map.front(), context, *function);

    ASSERT_FALSE(is_parsed);
    EXPECT_EQ(describe_signature(function), "(<invalid type> , <invalid type> ) -> bool");
    EXPECT_EQ(describe_function(function), "(return true)");
}

//see /docs/language/statements.md#return
TEST(function_parser, return_statement) {
    const std::vector<std::pair<std::string_view, std::string_view>> functions = {
        {"func f() -> bool { return true; }", "(return true)"},
        {"func f(i32 a, i32 b) -> i32 { return a + b * 2; }", "(return (+ a (* b 2)))"},
        {"func f() { return; }", "return"},
        {"func f() -> i32 { return -1; }", "(return (- 1))"},
        {"func f() -> i32 { return (1 + 2) * 3; }", "(return (* (+ 1 2) 3))"},
        {"func f() -> bool { return 1 < 2 && true; }", "(return (&& (< 1 2) true))"},
        {"func f() -> i32 { return f(); }", "(return f[])"},
        {"func f() -> string { return \"return\"; }", "(return \"return\")"},
        {"func f() -> ref i32 { return null; }", "(return null)"}
    };

    for (const auto &[function, expected] : functions) {
        SCOPED_TRACE(function);
        parsed_source source(function);
        ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
        EXPECT_EQ(describe_function(source.get_function("f")), expected);
        EXPECT_EQ(source.get_function("f")->ast->at(0).type, shade::ast_node_types::return_statement);
    }
}

TEST(function_parser, return_in_nested_blocks) {
    parsed_source source(R"(
        func f(i32 a) -> i32 {
            if (a > 1) { return 1; } else if (a) { return 2; } else { while (a) { return a; } }
            for (i32 i = 0; i < a; i = i + 1) { return i; }
            return 0;
        }
        struct s { func g(i32 a) -> i32 { return a; } func h() { return; } }
    )");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
    EXPECT_EQ(describe_function(source.get_function("f")),
              "(if (> a 1) {(return 1)}) (else-if bool(a) {(return 2)}) (else {(while bool(a) {(return a)})}) "
              "(for (define i (= i 0)) (< i a) (= i (+ i 1)) {(return i)}) (return 0)");
    EXPECT_EQ(describe_function(source.get_function("s::g")), "(return a)");
    EXPECT_EQ(describe_function(source.get_function("s::h")), "return");
}

TEST(function_parser, invalid_return) {
    for (const std::string_view function : {
        "func f() { return 1; }", "func f() -> i32 { return; }", "func f(i32 a) -> i32 { return a = 5; }", "func f() -> i32 { return i32 a; }", "func f() -> i32 { return return 1; }",
        "func f() -> i32 { return 1 2; }", "func f() -> i32 { return 1 +; }", "func f() -> i32 { return unknown; }", "func f() -> i32 { 1 + return 2; }", "func f() -> i32 { f(return 1); }"
    }) {
        SCOPED_TRACE(function);
        parsed_source source(function);
        EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
        EXPECT_EQ(describe_function(source.get_function("f")), "<error>");
    }

    //`return` is a statement, so it cannot be a part of the header of a loop
    for (const std::string_view header : {"return; 1; f()", "i32 i = 0; return; f()", "i32 i = 0; 1; return"}) {
        SCOPED_TRACE(header);
        parsed_source source(shade::cstring("func f() { for (") + header + ") { } }");
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
        EXPECT_EQ(describe_function(source.get_function("f")), "<error>");
    }
}

TEST(function_parser, return_outside_a_function) {
    shade::compile_context context;
    const auto tokens = shade::lexer("return;", context).tokenize();
    const auto node = shade::expression_parser::parse(tokens, 0, tokens.size() - 1, shade::host_type::module, context.get_program_structure().get_global_module(), context);
    EXPECT_EQ(describe_node(node), "<error>");
    EXPECT_EQ(context.get_errors().size(), 1);
}

//see /docs/language/statements.md#ending-the-program
TEST(function_parser, exit_statement) {
    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"exit;", "exit"},
        {"exit 1;", "(exit 1)"},
        {"exit -1;", "(exit (- 1))"},
        {"exit a + 1 * 2;", "(exit (+ a (* 1 2)))"},
        {"exit (a + 1) * 2;", "(exit (* (+ a 1) 2))"},
        {"exit g();", "(exit g[])"},
        {"if (a > 1) { exit 1; } else { while (a) { exit; } }", "(if (> a 1) {(exit 1)}) (else {(while bool(a) {exit})})"},
        {"{ exit 2; } exit 3;", "(block {(exit 2)}) (exit 3)"},
        //whether the code can be converted to an `i32` belongs to the checks of complete code
        {"exit \"a\";", "(exit \"a\")"}
    }) {
        SCOPED_TRACE(body);
        parsed_source source(shade::cstring("func g() -> i32 { return 1; } func f(i32 a) { ") + shade::cstring(body) + " }");
        EXPECT_EQ(source.describe_errors(), "");
        EXPECT_EQ(describe_function(source.get_function("f")), expected);
    }

    parsed_source source(R"(
        struct s { constructor() { exit 1; } destructor() { exit 2; } func g(i32 a) -> i32 { exit a; } }
        func h<T>(T x) -> T { exit 3; }
        func f() -> i32 { h(1); () { exit 4; }(); exit; }
        exit 5;
        module m { if (true) { exit; } }
    )");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_function(source.get_function("s::constructor")), "(exit 1)");
    EXPECT_EQ(describe_function(source.get_function("s::destructor")), "(exit 2)");
    EXPECT_EQ(describe_function(source.get_function("s::g")), "(exit a)");
    EXPECT_EQ(describe_function(source.get_function("h<i64>")), "(exit 3)");
    EXPECT_EQ(describe_function(source.get_function("f")), "h[1] (call (lambda)) exit");
    EXPECT_EQ(describe_module(source.get_module("")), "(exit 5)");
    EXPECT_EQ(describe_module(source.get_module("m")), "(if true {exit})");

    const auto &node = source.get_module("")->ast->front();
    EXPECT_EQ(node.type, shade::ast_node_types::exit_statement);
    ASSERT_EQ(node.get_child_node_count(), 2);
    EXPECT_EQ(node.get_child_node(0).type, shade::ast_node_types::unknown);
    EXPECT_EQ(node.get_child_node(1).value, "5");
}

TEST(function_parser, invalid_exit) {
    const std::string unknown_token = " Could not parse expression. Unknown token found.\n";

    for (const auto &[body, expected] : std::vector<std::pair<std::string_view, std::string>>{
        {"exit unknown;", "2:6" + unknown_token},
        {"exit exit 1;", "2:6" + unknown_token},
        {"a = exit;", "2:5" + unknown_token},
        {"i32 exit = 1;", "2:5 Invalid name. Expected an identifier.\n"},
        {"exit { x = 1 };", "2:6 Only a struct can be created with an initializer list, and `i32` is not one.\n"},
        {"for (a = 0; a < 1; exit) { }", "2:20 The update of a for loop cannot be an `exit`.\n"},
        {"for (i32 i = 0; i < 10; exit 1) { }", "2:25 The update of a for loop cannot be an `exit`.\n"},
        {"for (exit; a < 1; a = 1) { }", "2:6 The initializer of a for loop must be a declaration or an assignment.\n"}
    }) {
        expect_errors("func f(i32 a) {\n" + std::string(body) + " }", expected);
    }

    expect_errors("for (i32 i = 0; i < 10; exit 1) { }", "1:25 The update of a for loop cannot be an `exit`.\n");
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

    const auto &program = source.context.get_program_structure();
    const auto *first = source.get_function("first");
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

    const auto &program = source.context.get_program_structure();
    const auto *function = source.get_function("m::n::f");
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

    const auto &program = source.context.get_program_structure();
    const auto *first = source.get_function("m::c::first");
    const auto *second = source.get_function("m::c::second");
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

    const auto *function = source.get_function("f");
    ASSERT_EQ(function->arguments.size(), 2);
    EXPECT_EQ(function->arguments[0].name, "a");
    EXPECT_EQ(function->arguments[1].name, "b");
    EXPECT_EQ(describe_function(function), "");
}

TEST(function_parser, invalid_signatures) {
    for (const std::string_view function : {
        "func f(i32) { }", "func f(i32 a,) { }", "func f(,i32 a) { }", "func f(i32 a,,i32 b) { }", "func f(i32 a, , i32 b) { }",
        "func f(i32 5) { }", "func f(i32 if) { }", "func f(i32 ,i32 b) { }", "func f(i32 a b) { }", "func f(i32 a, i32 a) { }", "func f(unknown a) { }",
        "func f(owned i32 a) { }", "func f(i32 a;) { }",
        "func f() -> unknown { }", "func f() -> { }", "func f() -> i32 i32 { }", "func f() -> ref ptr i32 { }"
    }) {
        SCOPED_TRACE(function);
        parsed_source source(function);
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
        EXPECT_FALSE(source.get_function("f")->is_signature_valid);
        EXPECT_EQ(describe_function(source.get_function("f")), "");
    }

    for (const std::string_view function : {"func if() { }", "func 5() { }", "func new() { }"}) {
        SCOPED_TRACE(function);
        parsed_source source(function);
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();

        //the body of a function with an invalid name is not parsed.
        for (const std::string_view name : {"if", "5", "new"}) {
            if (const auto *definition = source.get_function(name)) {
                EXPECT_EQ(describe_function(definition), "<no body>");
            }
        }
    }
}

//see /docs/language/modules.md#program-start
TEST(function_parser, signature_of_main) {
    for (const std::string_view function : {
        "func main(i32 a) { }", "func main(i32 a = 1) { }", "func main() -> i32 { return 1; }", "func main<T>() { }", "private func main(string a) { }", "func main() { } func main(i32 a) { }"
    }) {
        SCOPED_TRACE(function);
        const auto column = std::string_view(function).rfind("main") + 1;
        expect_errors(function, "1:" + std::to_string(column) + " The function `main` in the global module cannot have parameters or a return type. Write `func main() { }`, and use `exit` for an exit code.\n");
    }

    //only the one in the global module is called at the start
    expect_errors("func main() { } module m { func main(i32 a) -> i32 { return a; } } struct s { func main<T>(T a) -> T { return a; } }", "");
    //what is wrong with a type is reported as well, and nothing else
    expect_errors("func main(unknown a) { }", "1:11 Expected a type and a name, but this is not a known type.\n");
}

static void expect_signatures(const std::vector<std::pair<std::string_view, std::string_view>> &functions) {
    for (const auto &[function, expected] : functions) {
        SCOPED_TRACE(function);
        parsed_source source(shade::cstring("struct point { } struct box<T> { } struct pair<K, V> { } ") + function);
        EXPECT_TRUE(source.context.get_errors().empty()) << source.describe_errors();
        EXPECT_EQ(describe_signature(source.get_function("f")), expected);
        EXPECT_NE(source.get_function("f")->ast, nullptr);
    }
}

static void expect_invalid_signatures(const std::vector<std::string_view> &functions, const std::string_view body = "") {
    for (const std::string_view function : functions) {
        SCOPED_TRACE(function);
        parsed_source source(shade::cstring("struct point { } struct box<T> { } struct pair<K, V> { } ") + function);
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
        EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
        EXPECT_FALSE(source.get_function("f")->is_signature_valid);
        EXPECT_EQ(describe_function(source.get_function("f")), body);
    }
}

//see /docs/language/functions.md#default-values
TEST(function_parser, default_values) {
    expect_signatures({
        {"func f(string path, bool write = false) { }", "(string path, bool write = false)"},
        {"func f(i32 a = 5) { }", "(i32 a = 5)"},
        {"func f(i32 a = -2 * (3 + 4), string b = \"x\" + 1, ref point c := null) { }", "(i32 a = (* (- 2) (+ 3 4)), string b = (+ \"x\" string(1)), ref point c = null)"},
        //a `<` belongs to the type before the `=`, and to the value after it
        {"func f(bool a = 1 < 2, pair<i32, i32> b = null, i32 c = 1 << 4, bool d = 3 > 2) { }", "(bool a = (< 1 2), pair<i32, i32> b = null, i32 c = (<< 1 4), bool d = (> 3 2))"},
        {"func f(string a = \",\", u8 b = ')') { }", "(string a = \",\", u8 b = 41)"},
        {"func f(i32[1 << 2] a, i32 b = 1) { }", "(i32[4] a, i32 b = 1)"}
    });
    expect_invalid_signatures({
        "func f(i32 a = 5, i32 b) { }", "func f(i32 a = 5, i32 b, i32 c = 6) { }", "func f(i32 a =) { }", "func f(i32 a = , i32 b = 1) { }", "func f(i32 a = 5 6) { }",
        "func f(i32 a = 5 = 6) { }", "func f(i32 a := 5) { }", "func f(i32 a <- 5) { }", "func f(i32 = 5) { }",
        //only constant expressions are allowed
        "func f(i32 a, i32 b = a) { }", "func f(i32 a = f()) { }"
    });
}

TEST(function_parser, types_in_signature) {
    expect_signatures({
        {"func f(ref func(i32) -> i32 g, i32 x) -> i32 { }", "(ref func(i32) -> i32 g, i32 x) -> i32"},
        {"func f(ref func(i32, i32) g) -> owned ref func(i32) -> i32 { }", "(ref func(i32, i32) g) -> owned ref func(i32) -> i32"},
        {"func f(i32[][4] a, box<point[]> b) -> pair<i32, box<i32>>[2 * 2] { }", "(i32[][4] a, box<point[]> b) -> pair<i32, box<i32>>[4]"}
    });
    expect_invalid_signatures({"func f(box a) { }", "func f(func() a) { }", "func f() -> box<i32, i32> { }", "func f() -> i32[0] { }"});
}

//see /docs/language/generics/declarations.md#generic-functions
TEST(function_parser, generic_functions) {
    expect_signatures({
        {"func f<T>(T a, T b) -> T { }", "<T>(T a, T b) -> T"},
        {"func f<Ta, Tb>(i32 a, i32 b) -> i32 { }", "<Ta, Tb>(i32 a, i32 b) -> i32"},
        {"func f<T, U>(T[] items, ref func(T) -> U g) -> U[] { }", "<T, U>(T[] items, ref func(T) -> U g) -> U[]"},
        {"func f<T>(const ref box<T> a, pair<T, i32>[2] b) -> owned ref T { }", "<T>(const ref box<T> a, pair<T, i32>[2] b) -> owned ref T"}
    });
    expect_invalid_signatures({
        "func f<>() { }", "func f<A, A>() { }", "func f<point>(point x) { }", "func f<T,>() { }", "func f<,T>() { }", "func f<i32>() { }", "func f<5>() { }", "func f<T U>() { }", "func f<T U>(T a) -> T { return a; }"
    }, "<no body>");
    expect_invalid_signatures({"func f<T>(T<i32> a) { }", "func f<T>(U a) { }"});
}

TEST(function_parser, generic_methods) {
    parsed_source source(R"(
        struct box<T> {
            func map<U>(ref func(T) -> U f, box<T> other) -> U { T a; U[2] b; box<U> c; }
        }
        func after<T, late_name>(T a) { }
    )");
    ASSERT_TRUE(source.context.get_errors().empty()) << source.describe_errors();

    const auto *box = source.context.get_program_structure().get_type_definition("box", 1);
    ASSERT_EQ(box->generic_parameters.size(), 1);
    EXPECT_EQ(box->generics, (std::vector<shade::cstring>{"T"}));
    EXPECT_TRUE(box->is_generic_type);

    const auto *map = source.get_function("box::map");
    EXPECT_EQ(describe_signature(map), "<U>(ref func(T) -> U f, box<T> other) -> U");
    EXPECT_EQ(map->arguments[1].type.generic_arguments[0].type, box->generic_parameters[0].get());
    EXPECT_EQ(map->return_type.type, map->generic_parameters[0].get());

    ASSERT_EQ(map->variables.size(), 3);
    EXPECT_EQ(map->variables[0].type_declaration.type, box->generic_parameters[0].get());
    EXPECT_EQ(describe_type(map->variables[1].type_declaration), "U[2]");
    EXPECT_EQ(describe_type(map->variables[2].type_declaration), "box<U>");

    //every function has its own parameters, also if they have the same name
    EXPECT_NE(source.get_function("after")->arguments[0].type.type, box->generic_parameters[0].get());
}

TEST(function_parser, invalid_names_of_generic_parameters) {
    for (const std::string_view code : {
        "struct box<T> { func map<T>() { } }", "struct box<T, T> { }", "struct box<> { }", "struct box<item> { } struct item { }", "struct box<box> { }",
        "module m { struct item { } struct box<item> { } }", "struct item { } module m { func f<item>() { } }", "struct box<if> { }"
    }) {
        SCOPED_TRACE(code);
        const parsed_source source(code);
        EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
        EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
    }
}

//see /docs/compiler/parser/definitions.md#functions
TEST(function_parser, everything_that_is_correct_is_stored) {
    for (const auto &[function, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"func f(missing a, i32 b) -> i32 { }", "(<invalid type> a, i32 b) -> i32"}, {"func f(i32 a, owned i32 b = 5) { }", "(i32 a, <invalid type> b = 5)"},
        {"func f(i32 5, i32 b) { }", "(i32 , i32 b)"}, {"func f(i32, i32 b) { }", "(i32 , i32 b)"}, {"func f(, i32 b) { }", "(<invalid type> , i32 b)"}, {"func f(i32 a b, i32 c) { }", "(i32 a, i32 c)"},
        {"func f(i32 a = missing, i32 b = 2) { }", "(i32 a = <error>, i32 b = 2)"}, {"func f(i32 a, string a, i32 b) { }", "(i32 a, string a, i32 b)"},
        {"func f(i32 a = 1, i32 b c = 2, i32 d = 3) { }", "(i32 a = 1, i32 b, i32 d = 3)"}, {"func f(i32 a) -> missing { }", "(i32 a) -> <invalid type>"}, {"func f<T U>(T a) -> i32 { }", "() -> <invalid type>"}
    }) {
        SCOPED_TRACE(function);
        parsed_source source(function);
        EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
        EXPECT_EQ(describe_signature(source.get_function("f")), expected);
    }
}

TEST(function_parser, every_error_in_a_function_is_reported_once) {
    const std::string unknown_type = " Expected a type and a name, but this is not a known type.\n";
    const std::string unknown_token = " Could not parse expression. Unknown token found.\n";

    expect_errors("func f(missing a, i32 b, wrong c) -> unknown {\na; b + a; c.x(1); i32 a; unknown; return a; }",
                  "1:8" + unknown_type + "1:26" + unknown_type + "1:38 Invalid type. Could not determine which type this is.\n2:23 A variable or parameter with this name already exists in this scope.\n2:26" + unknown_token);
    expect_errors("struct s { destructor(i32 x) {\nx; unknown; } }", "1:12 A destructor cannot have parameters.\n2:4" + unknown_token);
    expect_errors("struct s<T> { func g(missing a) {\nunknown; } func h<U>(U a, missing b) -> U { return a; } } func f(s<i32> a, s<u8> b) { a.g(1); b.g(1); a.h(1, 2) + 1; b.h(1, 2); }",
                  "1:22" + unknown_type + "2:27" + unknown_type + "2:1" + unknown_token);
}

//the signature has the only error, and no call is wrong for certain
TEST(function_parser, calls_to_a_function_with_an_error) {
    for (const std::string_view declaration : {
        "func g(missing a) -> i32 { return 1; }", "func g(i32 5) -> i32 { return 1; }", "func g(i32 a) -> missing { return 1; }", "func g(i32 a) -> { return 1; }", "func g<T U>(T a) -> i32 { return 1; }",
        "func g<T>(missing a) -> T { return null; }", "func g<T>(T a, missing b) -> T { return a; }", "func g<5>(i32 a) -> i32 { return 1; }"
    }) {
        for (const std::string_view calls : {"1 + g(2);", "i32 a = g(1, 2);", "g(1); g();", "ref func(i32) -> i32 a := null; g(g(1));"}) {
            const auto code = std::string(declaration) + " func f() { " + std::string(calls) + " }";
            SCOPED_TRACE(code);
            const parsed_source source(code.c_str());
            EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
        }
    }

    for (const std::string_view code : {
        "func g(missing a) -> i32 { return 1; } func h(ref func(i32) -> i32 a) { } func f() { g; h(g); }", "func g<T>(T a, missing b) { } func f() { g<i32>; g<i32>(1, 2); }", "func g<T, 5>(T a) { } func f() { g<i32, u8>; g<i32, u8>(1); }",
        "struct s { i32 x; constructor(missing a) { } } func f() { s(1); s a; s(); s(1, 2).x; }", "struct s { constructor(missing a) { } constructor(i32 a) { } } func f() { s(1); s a; s(); s[2] b; }",
        "struct s<T> { constructor(T a, missing b) { } } func f() { s(1, 2); s<i32>(1, 2); s<i32> a; }", "struct s<T> { constructor(missing b) { } constructor(T a) { } } func f() { s(1); s<i32>(1); s<i32> a; }",
        "struct s { func g(missing a) -> i32 { return 1; } func h() { 1 + g(1) + this.g(1); } } func f(s a) { 1 + a.g(1); }"
    }) {
        SCOPED_TRACE(code);
        const parsed_source source(code);
        EXPECT_EQ(source.context.get_errors().size(), 1) << source.describe_errors();
    }
}
