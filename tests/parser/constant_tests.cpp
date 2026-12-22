//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/ast/ast_node.hpp>
#include <compiler/compile_context.hpp>
#include <compiler/meta/constant_evaluator.hpp>
#include <compiler/meta/function_definition.hpp>
#include <compiler/meta/module_definition.hpp>
#include <compiler/meta/program_structure.hpp>
#include <compiler/meta/type_definition.hpp>
#include <compiler/meta/type_error.hpp>
#include <compiler/meta/variable_definition.hpp>
#include <shared/utils/cstring.hpp>

#include "parsed_source.hpp"

namespace {
    constexpr std::string_view not_constant = "Expected a constant expression. Only literals, constants, `sizeof`, enum values, integer conversions and calculations with them can be used.";
    constexpr std::string_view depends_on_itself = "The value of this constant depends on itself.";
    constexpr std::string_view no_value_yet = "This variable has no value yet, because its declaration has not run at this point.";

    std::string error(const std::string_view position, const std::string_view message) {
        return std::string(position) + " " + std::string(message) + "\n";
    }

    std::string not_known(const std::string_view position, const std::string_view name) {
        return error(position, "The value of `" + std::string(name) + "` is not known during compilation.");
    }

    /// The type of every local variable of `f`, such as `const i32 c; u8[4] a;`, or all errors. The body is on line 3.
    std::string describe_locals(const std::string_view code, const std::string_view body, const std::string_view signature = "(i32 n)") {
        parsed_source source(shade::cstring((std::string(code) + "\nfunc f" + std::string(signature) + " {\n" + std::string(body) + " }").c_str()));

        if (!source.context.get_errors().empty()) {
            return source.describe_errors();
        }

        std::string result;

        for (const auto &variable : source.get_function("f")->variables) {
            result += (result.empty() ? "" : " ") + describe_type(variable.type_declaration) + " " + variable.name.to_c_string() + ";";
        }

        return result;
    }

    /// The variables of the global module, or all errors.
    std::string describe_globals(const std::string_view code) {
        parsed_source source(code);
        return source.context.get_errors().empty() ? describe_variables(source.get_module("")) : source.describe_errors();
    }

    /// The types of the fields of a struct with its size, such as `u8[4] i32: 8`, or all errors.
    std::string describe_fields(const std::string_view code, const std::string_view path) {
        parsed_source source(code);

        if (!source.context.get_errors().empty()) {
            return source.describe_errors();
        }

        const auto *const type = source.context.get_program_structure().get_type_definition(path);
        std::string fields;

        for (const auto &field : type->fields) {
            fields += (fields.empty() ? "" : " ") + describe_type(field.type_declaration);
        }

        return fields + ": " + std::to_string(type->get_size());
    }

    const shade::variable_definition *find_global(parsed_source &source, const std::string_view name) {
        return source.get_module("")->find_variable(shade::cstring(std::string(name).c_str()));
    }

    /// The text of an expression in `f` between quotes, `null`, or the reason and position of the error. The expression is on line 3.
    std::string evaluate_string(const std::string_view expression, const std::string_view code = "") {
        parsed_source source(shade::cstring((std::string(code) + "\nfunc f(i32 n, string t) {\n" + std::string(expression) + "; }").c_str()));

        if (!source.context.get_errors().empty()) {
            return source.describe_errors();
        }

        const auto text = shade::constant_evaluator::evaluate_string(source.get_function("f")->ast->front());

        if (!text) {
            const auto &token = *text.error().node->token;
            return error(std::to_string(token.line) + ":" + std::to_string(token.column), text.error().get_message().to_c_string());
        }

        return *text ? "\"" + (*text)->to_std_string() + "\"" : "null";
    }
}

//see /docs/compiler/parser/constants.md#local-constants
TEST(constants, local_constants) {
    EXPECT_EQ(describe_locals("", "const i32 c = 4; u8[c] a;"), "const i32 c; u8[4] a;");
    EXPECT_EQ(describe_locals("", "const i32 c = 2 + 3; const i64 d = c * 2; u8[d - 1] a;"), "const i32 c; const i64 d; u8[9] a;");
    EXPECT_EQ(describe_locals("", "const u64 s = sizeof(i32); u8[s] a;"), "const u64 s; u8[4] a;");
    EXPECT_EQ(describe_locals("const i32 g = 3;", "const i32 c = g + 1; u8[c] a;"), "const i32 c; u8[4] a;");

    //a local variable is not visible before its declaration
    EXPECT_EQ(describe_locals("", "u8[c] a; const i32 c = 4;"), error("3:4", not_constant));
    EXPECT_EQ(describe_locals("", "{ const i32 c = 4; } u8[c] a;"), error("3:25", not_constant));

    //see /docs/language/variables.md#constants: the value is only known at runtime
    EXPECT_EQ(describe_locals("", "const i32 m = n; u8[m] a;"), not_known("3:21", "m"));
    EXPECT_EQ(describe_locals("", "i32 k = 4; u8[k] a;"), error("3:15", not_constant));
    EXPECT_EQ(describe_locals("", "u8[c] a;", "(const i32 c)"), not_known("3:4", "c"));
    EXPECT_EQ(describe_locals("", "const i32 c; u8[c] a;"), not_known("3:17", "c"));
    EXPECT_EQ(describe_locals("", "const i32 c := 4; u8[c] a;"), error("3:13", "The address of a `const i32` cannot change. Use `=` to change the value.") + not_known("3:22", "c"));
}

//see /docs/compiler/parser/constants.md#local-constants
TEST(constants, types_of_local_constants) {
    EXPECT_EQ(describe_locals("", "const u8 c = 4; u8[c] a;"), "const u8 c; u8[4] a;");
    EXPECT_EQ(describe_locals("", "const f64 c = 4; u8[c] a;"), error("3:21", "Expected an integer."));

    //only an integer constant can be a size
    EXPECT_EQ(describe_locals("", "const bool c = true; u8[c] a;"), error("3:25", "Expected an integer."));

    //these types never make a constant
    EXPECT_EQ(describe_locals("", "i32 c = 4; u8[c] a;"), error("3:15", not_constant));
    //the element of a `const` array is not calculated
    EXPECT_EQ(describe_locals("", "const i32[1] c = { 4 }; u8[c[0]] a;"), error("3:29", "Expected an integer."));
}

//see /docs/compiler/parser/constants.md#calculating
TEST(constants, values_of_constants) {
    EXPECT_EQ(describe_locals("", "const u8 c = 300; u8[c] a;"), error("3:14", "This number does not fit in the type `u8`."));
    EXPECT_EQ(describe_locals("", "const u64 c = 9223372036854775808; u8[c] a;"), error("3:39", "This number does not fit in the type `i64`."));
    EXPECT_EQ(describe_locals("", "const i32 c = 0; u8[c] a;"), error("3:21", "The size of an array must be at least 1."));
    EXPECT_EQ(describe_locals("", "const i32 c = -1; u8[c] a;"), error("3:22", "The size of an array must be at least 1."));
}

//see /docs/language/types/enums.md#enums
TEST(constants, enum_constants) {
    constexpr std::string_view colors = "enum color { red, green, blue }";

    EXPECT_EQ(describe_locals(colors, "const color c = color::blue; u8[i32(c) + 1] a;"), "const color c; u8[3] a;");
    EXPECT_EQ(describe_locals(colors, "const color c = color(1); u8[u8(c)] a;"), "const color c; u8[1] a;");
    EXPECT_EQ(describe_locals(colors, "const color c = color::blue; u8[c] a;"), error("3:33", "A value of the type `color` cannot be converted to `i64` automatically."));
}

//see /docs/compiler/parser/constants.md#generic-code
TEST(constants, generic_code) {
    expect_errors("func g<T>() { const u64 s = sizeof(T); u8[s] a; }", not_known("1:43", "s"));
    expect_errors("func g<T>(T v) { const T c = v; u8[c] a; }", not_known("1:36", "c"));
    expect_errors("func g<T>() { const u64 s = sizeof(ref T); u8[s] a; }", "");
}

//see /docs/compiler/parser/constants.md#constants-of-a-module
TEST(constants, constants_of_a_module) {
    EXPECT_EQ(describe_globals("const u64 buffer_size = 4 * 1024; u8[buffer_size] buffer;"), "const u64 buffer_size; u8[4096] buffer;");

    //see Q206: a constant can be used in a type wherever it is declared
    EXPECT_EQ(describe_globals("u8[max_count] items; const i32 max_count = 16;"), "const i32 max_count; u8[16] items;");
    EXPECT_EQ(describe_fields("struct s { u8[max_count] items; } const i32 max_count = 16;", "s"), "u8[16]: 16");
    EXPECT_EQ(describe_fields("struct s { u8[m::limit] items; } module m { const i32 limit = 3; }", "s"), "u8[3]: 3");
    EXPECT_EQ(describe_fields("module m { const i32 limit = 3; struct s { u8[limit] items; } }", "m::s"), "u8[3]: 3");

    //each constant can only use the constants before it
    EXPECT_EQ(describe_globals("const i32 a = 2; const i32 b = a * 3; u8[b] x;"), "const i32 a; const i32 b; u8[6] x;");
    EXPECT_EQ(describe_globals("const i32 b = a * 3; const i32 a = 2; u8[b] x;"), not_known("1:42", "b") + error("1:15", no_value_yet));
    EXPECT_EQ(describe_globals("i32 n = 2; const i32 b = n; u8[b] x;"), not_known("1:32", "b"));

    //a statement still cannot use a variable of a module before its declaration
    EXPECT_EQ(describe_globals("i32 x = c; const i32 c = 1;"), error("1:9", no_value_yet));

    EXPECT_EQ(describe_globals("module m { private const i32 limit = 3; } u8[m::limit] a;"), error("1:46", "`m::limit` is private, so it can only be used inside the module `m`."));
}

//see /docs/compiler/parser/constants.md#what-is-stored
TEST(constants, what_is_stored) {
    parsed_source source("const i32 a = 2; const i32 b = a * 3; i32 n = 4; const i32 m = n; const string s = \"x\"; const i32 later = c; const i32 c = 1;");
    ASSERT_EQ(source.describe_errors(), error("1:107", no_value_yet));

    const auto expect_constant = [&source](const std::string_view name, const std::string_view value) {
        SCOPED_TRACE(name);
        const auto *const variable = find_global(source, name);
        ASSERT_NE(variable, nullptr);
        EXPECT_TRUE(variable->is_constant());
        EXPECT_EQ(variable->constant_state, shade::layout_state::known);
        EXPECT_EQ(describe_node(*variable->variable_expression), value);
    };

    expect_constant("a", "2");
    expect_constant("b", "(* a 3)");
    expect_constant("s", "\"x\"");
    expect_constant("c", "1");

    for (const std::string_view name : {"n", "m", "later"}) {
        SCOPED_TRACE(name);
        const auto *const variable = find_global(source, name);
        ASSERT_NE(variable, nullptr);
        EXPECT_FALSE(variable->is_constant());
        EXPECT_EQ(variable->constant_state, shade::layout_state::known);
    }

    //the value of a constant is parsed once, and step 4 uses that node
    EXPECT_EQ(describe_module(source.get_module("")), "(define a (= a 2)) (define b (= b (* a 3))) (define n (= n 4)) (define m (= m n)) (define s (= s \"x\")) <error> (define c (= c 1))");
}

//see /docs/compiler/parser/constants.md#using-a-constant
TEST(constants, references_keep_the_value) {
    parsed_source source("const i32 c = 4;\nfunc f() {\nconst i32 d = c + 1;\ni32 x = d; }");
    ASSERT_EQ(source.describe_errors(), "");

    const auto &body = *source.get_function("f")->ast;
    const auto &c_reference = body[0].get_child_node(0).get_child_node(1).get_child_node(0);
    const auto &d_reference = body[1].get_child_node(0).get_child_node(1);

    ASSERT_EQ(c_reference.type, shade::ast_node_types::variable_reference);
    ASSERT_NE(c_reference.constant_value, nullptr);
    EXPECT_EQ(c_reference.constant_value.get(), find_global(source, "c")->variable_expression.get());
    ASSERT_NE(d_reference.constant_value, nullptr);
    EXPECT_EQ(describe_node(*d_reference.constant_value), "(+ c 1)");
}

//see /docs/compiler/parser/constants.md#errors: errors in a constant are reported once
TEST(constants, errors_in_a_constant) {
    expect_errors("const i32 c = 1 +;", "1:17 `+` has no value to its right.\n");

    //see Q211: it is not a constant, so a constant expression that uses it gives an error of its own, in the order of the steps of pass 2
    expect_errors("const i32 c = 1 +; u8[c] a; struct s { u8[c] x; } enum e { y = c } func f() { u8[c] b; i32[2][c] d; i32 x = c; }",
                  "1:17 `+` has no value to its right.\n"
                  "1:64 Expected a constant expression with an integer value.\n" +
                  not_known("1:43", "c") + not_known("1:23", "c") + not_known("1:82", "c") + not_known("1:95", "c"));
    expect_errors("const i32 c = g(); func g() -> i32 { return 1; }", "");
    expect_errors("const i32 c = g(); u8[c] a; func g() -> i32 { return 1; }", not_known("1:23", "c"));
    expect_errors("const i32 c = 1; const i32 c = 2;", "1:28 A variable with this name already exists in this module.\n");
    //the same error as for a variable that is not `const`
    expect_errors("nothing c = 1;", "1:9 Only a variable, field or element can be assigned to, or the type of the declaration is unknown.\n");
    expect_errors("const nothing c = 1;", "1:7 Only a variable, field or element can be assigned to, or the type of the declaration is unknown.\n");
}

//see /docs/language/variables.md#errors: constant depends on itself
TEST(constants, constant_depends_on_itself) {
    expect_errors("const i32 a = a;", error("1:15", no_value_yet));

    //see Q210: the part that finds the circle reports it
    expect_errors("const u64 a = sizeof(s); struct s { u8[a] x; }", error("1:15", "The size of this type is needed to determine that same size."));
    expect_errors("struct t { u8[a] x; } const u64 a = sizeof(s); struct s { u8[a] x; }", error("1:37", "The size of this type is needed to determine that same size."));
    //see Q211: `a` is not a constant after that error
    expect_errors("const i32 a = i32(e::y); enum e { y = a }", error("1:19", "The value of this name depends on itself.") + error("1:39", "Expected a constant expression with an integer value."));
    expect_errors("enum e { y = a } const i32 a = i32(f::q); enum f { q = a }", error("1:56", depends_on_itself));
}

//see /docs/language/variables.md#constants
TEST(constants, default_values_and_enum_values) {
    expect_errors("const string default_name = \"shade\"; func open(string name = default_name) { }", "");
    expect_errors("const i32 base = 10; struct s { i32 x = base * 2; }", "");
    expect_errors("i32 n = 1; const i32 m = n; func g(i32 x = m) { }", not_known("1:44", "m"));
    expect_errors("i32 n = 1; func g(i32 x = n) { }", error("1:27", not_constant));
    expect_errors("const i32 base = 10; enum e { a = base, b }", "");
    expect_errors("func g(i32 x = later) { } const i32 later = 1;", "");

    parsed_source source("const i32 base = 10; enum e { a = base, b }");
    const auto *const enum_definition = source.context.get_program_structure().get_type_definition("e");
    ASSERT_NE(enum_definition, nullptr);
    ASSERT_EQ(enum_definition->enum_entries.size(), 2);
    EXPECT_EQ(enum_definition->enum_entries[0].value, 10);
    EXPECT_EQ(enum_definition->enum_entries[1].value, 11);
}

//see /docs/compiler/parser/constants.md#local-constants: a block of a module-level statement
TEST(constants, constants_in_a_module_block) {
    expect_errors("if (true) { const i32 c = 3; u8[c] a; }", "");
    expect_errors("if (true) { const i32 c = 3; } u8[c] a;", error("1:35", not_constant));
}

//see /docs/compiler/type-checker.md#constant-strings
TEST(constants, constant_strings) {
    for (const auto &[expression, expected] : std::vector<std::pair<std::string_view, std::string_view>>{
        {"\"abc\"", "\"abc\""},
        {"\"\"", "\"\""},
        {"null", "null"},
        {"\"lib\" + \"m\"", "\"libm\""},
        {"\"a\" + (\"b\" + \"c\") + \"\"", "\"abc\""},
        {"\"total: \" + 5", "\"total: 5\""},
        {"1 + 2 + \"a\"", "\"3a\""},
        {"\"a\" + 1 + 2", "\"a12\""},
        {"\"a\" + -1", "\"a-1\""},
        {"\"a\" + 0xFF", "\"a255\""},
        {"\"a\" + sizeof(i32)", "\"a4\""},
        {"\"a\" + u8(300)", "\"a44\""},
        {"\"a\" + true + false", "\"atruefalse\""},
        //a character literal next to a string is the character itself, but in a calculation it is a number
        {"\"a\" + 'b'", "\"ab\""},
        {"'b' + \"a\"", "\"ba\""},
        {"\"a\" + 'é' + '€' + '😀'", "\"aé€😀\""},
        {"\"a\" + ('b' + 1)", "\"a99\""},
        //a string literal can look like another kind of value
        {"\"98\" + \"true\" + \"null\"", "\"98truenull\""}
    }) {
        SCOPED_TRACE(expression);
        EXPECT_EQ(evaluate_string(expression), expected);
    }
}

//see /docs/compiler/type-checker.md#constant-strings
TEST(constants, constant_strings_with_constants) {
    for (const auto &[expression, code, expected] : std::vector<std::tuple<std::string_view, std::string_view, std::string_view>>{
        {"s", "const string s = \"x\";", "\"x\""},
        {"s", "const string s = \"\";", "\"\""},
        {"s", "const string s = null;", "null"},
        {"s + \"c\"", "const string r = \"a\"; const string s = r + \"b\";", "\"abc\""},
        {"m::s", "module m { const string s = \"x\"; }", "\"x\""},
        //the initial value is converted to a string
        {"s", "const string s = 5;", "\"5\""},
        {"s", "const string s = 'b';", "\"b\""},
        {"s", "const string s = true;", "\"true\""},
        //a constant that is not a string is always joined as a number or `bool`
        {"\"a\" + c", "const u8 c = 'b';", "\"a98\""},
        {"c + \"a\"", "const i8 c = -5;", "\"-5a\""},
        {"\"a\" + c", "const u64 c = 18446744073709551615;", "\"a18446744073709551615\""},
        {"\"a\" + (c + 1)", "const i32 c = 5;", "\"a6\""},
        {"\"a\" + b", "const bool b = false;", "\"afalse\""},
        {"\"a\" + b", "const bool c = true; const bool b = c;", "\"atrue\""},
        {"\"a\" + b", "const bool b = 5;", "\"atrue\""},
        {"\"a\" + b", "const bool b = 0;", "\"afalse\""}
    }) {
        SCOPED_TRACE(std::string(code) + " " + std::string(expression));
        EXPECT_EQ(evaluate_string(expression, code), expected);
    }
}

//see /docs/compiler/type-checker.md#constant-strings
TEST(constants, strings_that_are_not_constant) {
    EXPECT_EQ(evaluate_string("t"), not_known("3:1", "t"));
    EXPECT_EQ(evaluate_string("\"a\" + t"), not_known("3:7", "t"));
    EXPECT_EQ(evaluate_string("\"a\" + n"), not_known("3:7", "n"));
    EXPECT_EQ(evaluate_string("s", "string s = \"x\";"), not_known("3:1", "s"));

    //the text must be the same as in the running program
    EXPECT_EQ(evaluate_string("\"a\" + 0.5"), not_known("3:7", "0.5"));
    EXPECT_EQ(evaluate_string("\"a\" + d", "const f64 d = 4;"), not_known("3:7", "d"));

    //`null` is a constant without a text, so it cannot be joined
    EXPECT_EQ(evaluate_string("s + \"a\"", "const string s = null;"), not_known("3:1", "s"));

    EXPECT_EQ(evaluate_string("\"a\" + (1 < 2)"), not_known("3:10", "<"));
    EXPECT_EQ(evaluate_string("true ? \"a\" : \"b\""), not_known("3:6", "?"));
    EXPECT_EQ(evaluate_string("string(5)"), not_known("3:1", ""));
    EXPECT_EQ(evaluate_string("\"a\" + string(5)"), not_known("3:7", ""));

    //an integer gives the error of its own calculation
    EXPECT_EQ(evaluate_string("\"a\" + 1 / 0"), error("3:9", "Division by zero."));
}

//see /docs/compiler/type-checker.md#constant-strings
TEST(constants, joined_values_in_a_constant_string) {
    for (const auto &[expression, code, expected] : std::vector<std::tuple<std::string_view, std::string_view, std::string_view>>{
        {"s", "const string s = \"a\" + 5;", "\"a5\""},
        {"s", "const string s = 1 + 2 + \"a\";", "\"3a\""},
        {"s", "const string s = \"a\" + true + 'b';", "\"atrueb\""},
        {"s", "const string s = \"a\" + sizeof(i32) + u8(300);", "\"a444\""},
        {"s", "const i32 c = 5; const bool b = false; const string s = \"a\" + c + b;", "\"a5false\""},
        {"s + 6", "const string r = \"a\" + 5; const string s = r;", "\"a56\""}
    }) {
        SCOPED_TRACE(code);
        EXPECT_EQ(evaluate_string(expression, code), expected);
    }

    for (const std::string_view value : {"\"a\" + 0.5", "\"a\" + d", "\"a\" + string(5)", "string(5)", "\"a\" + n", "\"a\" + (1 < 2)"}) {
        SCOPED_TRACE(value);
        EXPECT_EQ(evaluate_string("s", "i32 n = 1; const f64 d = 4; const string s = " + std::string(value) + ";"), not_known("3:1", "s"));
    }

    parsed_source source("func f() { const string s = \"a\" + 5; const string t = \"a\" + 0.5; }");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_TRUE(source.get_function("f")->variables.at(0).is_constant());
    EXPECT_FALSE(source.get_function("f")->variables.at(1).is_constant());
}

//see /docs/compiler/type-checker.md#literals-and-constants: a constant string is never an integer
TEST(constants, joined_strings_are_not_integers) {
    expect_errors("u8[\"a\" + 5] a;", error("1:10", "Expected an integer."));
    expect_errors("func g<T>() { u8[\"a\" + sizeof(T)] a; }", error("1:24", "Expected an integer."));
    expect_errors("enum e { x = \"a\" + 5 }", error("1:14", "Expected a constant expression with an integer value."));
    expect_errors("func f(i32[] a) { a[\"a\" + 5]; }", error("1:27", "Expected an integer."));
    expect_errors("func f(i32 n) { i32[n][\"a\" + 5]; }", error("1:30", "Expected an integer."));
}
