//
// Created by Laurens Ruijtenberg on 20/12/2026.
//

#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/meta/constant_evaluator.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/module_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <compiler/frontend/meta/type_error.hpp>
#include <compiler/frontend/meta/variable_definition.hpp>
#include <shared/utils/cstring.hpp>

#include "../analysis/analyzed_source.hpp"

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
            return error(std::to_string(token.position.line) + ":" + std::to_string(token.position.column), text.error().get_message().to_c_string());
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
    //the size can depend on a generic parameter through a constant, see /docs/language/types/arrays.md#arrays
    expect_errors("func g<T>() { const u64 s = sizeof(T); u8[s] a; }", "");
    expect_errors("func g<T>(T v) { const T c = v; u8[c] a; }", not_known("1:36", "c"));
    expect_errors("func g<T>() { const u64 s = sizeof(ref T); u8[s] a; }", "");
}

//see /docs/compiler/parser/constants.md#generic-code
TEST(constants, constants_that_depend_on_a_generic_parameter) {
    parsed_source source(R"(
        func g<T>(T x, i32 n) {
            const u64 s = sizeof(T) * 2;
            const u64 t = s + 1;
            u8[s] a;
            u8[t * 2] b;
            const i32 k = i32(s);
            const i64 w = k;
            u8[w] c;
            i32[n][s];
        }
        func f(i16 v) { g(v, 1); }
    )");
    ASSERT_EQ(source.describe_errors(), "");

    const auto describe_arrays = [](const shade::function_definition &function) {
        std::string types;

        for (const auto &variable : function.variables) {
            if (variable.type_declaration.is_array()) {
                types += describe_type(variable.type_declaration) + ";";
            }
        }

        return types + describe_type_of(function.ast->back());
    };

    //the calculation itself is written, so it does not matter which constants it was divided over
    EXPECT_EQ(describe_arrays(*source.get_function("g")), "u8[(sizeof(T) * 2)];u8[(((sizeof(T) * 2) + 1) * 2)];u8[i64(i32((sizeof(T) * 2)))];owned i32[][(sizeof(T) * 2)]");
    EXPECT_EQ(describe_arrays(*source.get_function("f")->ast->back().related_function_definition), "u8[4];u8[10];u8[4];owned i32[][4]");

    expect_errors("func g<T>() { const u64 s = sizeof(T); u8[s - 4] a; }\nfunc f() {\ng<i64>();\ng<i32>(); }", "4:1 `g<i32>` cannot be used: The size of an array must be at least 1 (1:43).\n");
    expect_errors("func g<T>() { const f64 s = sizeof(T); u8[s] a; }", not_known("1:43", "s"));
    //the size of another type is an error in the generic code itself
    expect_errors("func g<T>() { const char c = char(sizeof(T)); u8[c] a; }", not_known("1:50", "c"));
    expect_errors("enum color { red } func g<T>() { const color c = color(sizeof(T)); u8[i32(c)] a; }", "");
    //a local constant does not have to be captured
    expect_errors("func g<T>() { const u64 s = sizeof(T); var h := []() -> u64 { u8[s] a; return s; }; }\nfunc f() { g<i32>(); }", "");
}

//see /docs/language/functions.md#capturing-variables: a constant is never captured
TEST(constants, generic_constants_in_a_lambda) {
    for (const std::string_view declaration : {
        "const u64 s = sizeof(T);", "const string s = \"a\" + sizeof(T);", "const string s = \"\" + sizeof(T) * 0.5 + true;", "const f64 s = sizeof(T);", "const f64 s = sizeof(T) * 0.5;", "const f32 s = sizeof(T) / 2;",
        "const char s = char(sizeof(T) + 97);", "const string s = \"\" + char(sizeof(T) + 97);", "const color s = color(sizeof(T) / 8);", "const i32 s = i32(sizeof(T)) + 1;",
        "const f64 r = sizeof(T); const f64 s = r * 2;", "const string r = \"a\" + sizeof(T); const string s = r + r;", "const bool r = true; const string s = \"\" + r + sizeof(T);"
    }) {
        const std::string start = "enum color { red, green } func g<T>(T v) { " + std::string(declaration) + " var h := [";
        expect_errors(start + "]() { var a = s; }; }\nfunc f(i32 n) { g(n); }", "");
        expect_errors(start + "s]() { var a = s; }; }\nfunc f(i32 n) { g(n); }", error("1:" + std::to_string(start.length() + 1), "`s` is a constant, so it can be used without capturing it."));
    }
}

//see /docs/language/variables.md#constants: a `const` with a generic type is not a constant, also if the type is known in an instance
TEST(constants, constant_with_a_generic_type) {
    for (const std::string_view value : {"5", "v"}) {
        const std::string start = "func g<T>(T v) { const T s = " + std::string(value) + "; var h := [";
        expect_errors(start + "s]() -> T { return s; }; }\nfunc f(i32 n) { g(n); }", "");
        const std::string without_capture = start + "]() -> T { return s; }; }\nfunc f(i32 n) { g(n); }";
        expect_errors(without_capture, error("1:" + std::to_string(without_capture.find("return s") + 8), "`s` is not in the capture list."));
    }

    expect_errors("struct box<T> { T x; func g() { const T s = 5; var h := [s]() -> T { return s; }; } } func f(box<i32> b) { b.g(); }", "");
    //its value is not calculated either, so an overflow is only seen when the program runs
    expect_errors("func g<T>(T v) { const T s = 127; var a = s + s; }\nfunc f(i8 n) { g(n); }", "");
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

    //only a conversion of an integer or `char` is a constant expression
    EXPECT_EQ(evaluate_string("\"a\" + f64(4)"), not_known("3:7", ""));
    EXPECT_EQ(evaluate_string("\"a\" + d", "const f64 d = f64(4);"), not_known("3:7", "d"));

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

    for (const std::string_view value : {"\"a\" + f64(4)", "\"a\" + d", "\"a\" + string(5)", "string(5)", "\"a\" + n", "\"a\" + (1 < 2)"}) {
        SCOPED_TRACE(value);
        EXPECT_EQ(evaluate_string("s", "i32 n = 1; const f64 d = f64(4); const string s = " + std::string(value) + ";"), not_known("3:1", "s"));
    }

    parsed_source source("func f() { const string s = \"a\" + 5; const string t = \"a\" + f64(0.5); }");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_TRUE(source.get_function("f")->variables.at(0).is_constant());
    EXPECT_FALSE(source.get_function("f")->variables.at(1).is_constant());
}

//see /docs/compiler/type-checker.md#constant-strings: the text is the same as that of the running program
TEST(constants, floating_point_values_in_a_constant_string) {
    for (const auto &[expression, code, expected] : std::vector<std::tuple<std::string_view, std::string_view, std::string_view>>{
        {"\"a\" + 0.5", "", "\"a0.5\""},
        {"\"\" + 2.0", "", "\"2.0\""},
        {"\"\" + 1.0 / 3", "", "\"0.3333333333333333\""},
        {"\"\" + (0.1 + 0.2)", "", "\"0.30000000000000004\""},
        {"\"\" + -0.0", "", "\"-0.0\""},
        {"\"\" + -7.5 % 2", "", "\"-1.5\""},
        {"\"\" + 1.0 / 0", "", "\"inf\""},
        {"\"\" + -1.0 / 0", "", "\"-inf\""},
        {"\"\" + 0.0 / 0", "", "\"nan\""},
        {"\"\" + 1e300", "", "\"1e+300\""},
        {"\"a\" + d", "const f64 d = 4;", "\"a4.0\""},
        {"\"a\" + d", "const f64 d = 1 / 2;", "\"a0.5\""},
        {"\"a\" + d", "const f64 d = true;", "\"a1.0\""},
        {"\"a\" + d", "const i32 n = 3; const f64 d = n;", "\"a3.0\""},
        {"\"a\" + c * 0.5", "const i32 c = 3;", "\"a1.5\""},
        {"\"a\" + d", "const i8 n = -3; const f64 d = n * 0.5;", "\"a-1.5\""},
        //the nearest `f32`, and not that of the `f64`
        {"\"\" + x", "const f32 x = 0.1;", "\"0.1\""},
        {"\"\" + x * 3", "const f32 x = 0.1;", "\"0.3\""},
        {"\"\" + x * d", "const f32 x = 0.1; const f64 d = 1;", "\"0.10000000149011612\""},
        {"\"\" + x", "const f64 d = 0.1; const f32 x = d;", "\"0.1\""},
        {"\"\" + x", "const f32 x = 16777217;", "\"16777216.0\""}
    }) {
        SCOPED_TRACE(std::string(code) + " " + std::string(expression));
        EXPECT_EQ(evaluate_string(expression, code), expected);
    }

    parsed_source source("func f() { const i32 n = 3; const f64 d = n * 0.5; const string s = \"a\" + d; }");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_TRUE(source.get_function("f")->variables.at(1).is_constant());
    EXPECT_TRUE(source.get_function("f")->variables.at(2).is_constant());
}

//see /docs/compiler/type-checker.md#literals-and-constants: a constant string is never an integer
TEST(constants, joined_strings_are_not_integers) {
    expect_errors("u8[\"a\" + 5] a;", error("1:10", "Expected an integer."));
    expect_errors("func g<T>() { u8[\"a\" + sizeof(T)] a; }", error("1:24", "Expected an integer."));
    expect_errors("enum e { x = \"a\" + 5 }", error("1:14", "Expected a constant expression with an integer value."));
    expect_errors("func f(i32[] a) { a[\"a\" + 5]; }", error("1:27", "Expected an integer."));
    expect_errors("func f(i32 n) { i32[n][\"a\" + 5]; }", error("1:30", "Expected an integer."));
}

//see /docs/language/variables.md#constants
TEST(constants, characters) {
    for (const auto &[expression, code, expected] : std::vector<std::tuple<std::string_view, std::string_view, std::string_view>>{
        {"\"a\" + c", "const char c = 'b';", "\"ab\""},
        {"\"a\" + c", "const char b = '€'; const char c = b;", "\"a€\""},
        {"c + \"a\" + 'é'", "const char c = '😀';", "\"😀aé\""},
        {"s", "const char c = 'b'; const string s = c;", "\"b\""},
        {"s", "const char c = 'b'; const string s = \"a\" + c + 1;", "\"ab1\""},
        //a literal that has become a number is joined as that number
        {"\"a\" + c", "const i32 c = 'b';", "\"a98\""},
        {"\"a\" + u8('b')", "", "\"a98\""}
    }) {
        SCOPED_TRACE(std::string(code) + " " + std::string(expression));
        EXPECT_EQ(evaluate_string(expression, code), expected);
    }

    expect_errors("const char c = 'b'; func g(char a = c, char b = 'x') { } struct s { char a = c; }", "");
    //a `char` is not a number, so it is no size either
    EXPECT_EQ(describe_locals("const char c = 'b';", "u8[c] a;"), error("3:4", "Expected an integer."));
    EXPECT_EQ(describe_locals("", "u8[sizeof(char)] a;"), "u8[4] a;");
}

namespace {
    /// Constants that each contain the text of the one before them twice, such as `const string s1 = s0 + s0;`.
    std::string get_doubled_constants(const std::string_view first_text, const size_t count) {
        auto code = "const string s0 = \"" + std::string(first_text) + "\";\n";

        for (size_t index = 1; index <= count; ++index) {
            const auto previous = "s" + std::to_string(index - 1);
            code += "const string s" + std::to_string(index) + " = " + previous + " + " + previous + ";\n";
        }

        return code;
    }
}

//see /docs/language/types/primitive-types.md#errors
TEST(constants, longest_text) {
    constexpr std::string_view too_long = "This text is known during compilation, and is longer than the maximum of 16777216 bytes.";

    //2^24 bytes is exactly the maximum
    expect_errors(get_doubled_constants("a", 24), "");
    expect_errors(get_doubled_constants("a", 24) + "const string e = s24 + \"\";", "");
    expect_errors(get_doubled_constants("a", 24) + "const string e = s24 + 'b';", error("26:22", too_long));
    expect_errors(get_doubled_constants("a", 24) + "func f() { s24 + 1; \"a\" + s24 + 5; }", error("26:16", too_long) + error("26:25", too_long));

    //the texts would be far too long for the memory, and empty ones would take far too much time
    const parsed_source source(shade::cstring(get_doubled_constants("a", 200).c_str()));
    EXPECT_TRUE(source.describe_errors().starts_with(error("26:24", too_long))) << source.describe_errors();
    expect_errors(get_doubled_constants("", 200), "");
    EXPECT_EQ(evaluate_string("s200", get_doubled_constants("", 200)), "\"\"");

    //a text that is not known has no limit
    expect_errors(get_doubled_constants("a", 24) + "func f(string s) { s + s24 + s24; }", "");
}

//see /docs/language/variables.md#constants: conversions between integers and characters
TEST(constants, conversions_of_characters) {
    for (const auto &[code, body, expected] : std::vector<std::tuple<std::string_view, std::string_view, std::string_view>>{
        {"", "u8[i32('a')] a;", "u8[97] a;"},
        {"const char c = 'b';", "u8[i32(c)] a;", "u8[98] a;"},
        {"const char c = char(233);", "u8[i32(c)] a;", "u8[233] a;"},
        {"", "const char c = char(98); const char d = c; const i32 k = i32(d) + 1; u8[k] a;", "const char c; const char d; const i32 k; u8[99] a;"},
        //the lowest bits of 0x20AC
        {"", "u8[u8('€')] a;", "u8[172] a;"},
        {"const char c = '€';", "u8[u8(c)] a;", "u8[172] a;"},
        {"const char c = 'é';", "u8[i32(i8(c)) + 24] a;", "u8[1] a;"},
        //no characters
        {"", "u8[i32(char(0xD800))] a;", "u8[65533] a;"},
        {"", "u8[i32(char(0x110000))] a;", "u8[65533] a;"},
        {"", "u8[i32(char(-1))] a;", "u8[65533] a;"},
        {"", "u8[i32(char(0x100000041))] a;", "u8[65533] a;"},
        {"const u64 k = 0xFFFFFFFFFFFFFFFF;", "u8[i32(char(k))] a;", "u8[65533] a;"},
        {"const i8 k = -1;", "u8[i32(char(k))] a;", "u8[65533] a;"},
        {"const u8 k = 255;", "u8[i32(char(k))] a;", "u8[255] a;"},
        {"", "u8[i32(char('b'))] a;", "u8[98] a;"},
        {"", "u8[i32(char(sizeof(i64)))] a;", "u8[8] a;"},
        {"module m { const char c = char(3); }", "u8[i32(m::c)] a;", "u8[3] a;"}
    }) {
        SCOPED_TRACE(std::string(code) + " " + std::string(body));
        const auto result = describe_locals(code, body);
        EXPECT_TRUE(result.ends_with(expected)) << result;
    }

    //the number of a constant must be known, and a `char` itself is no size
    EXPECT_EQ(describe_locals("", "u8[i32(char(n))] a;"), error("3:13", not_constant));
    EXPECT_EQ(describe_locals("", "const char c = char(n); u8[i32(c)] a;"), not_known("3:32", "c"));
    EXPECT_EQ(describe_locals("", "u8[char(5)] a;"), error("3:4", "Expected an integer."));
    EXPECT_EQ(describe_locals("", "const char c = char(5); u8[c] a;"), error("3:28", "Expected an integer."));
    EXPECT_EQ(describe_locals("", "i32[n][char(5)];"), error("3:8", "Expected an integer."));
}

//see /docs/language/variables.md#constants
TEST(constants, characters_in_enums_and_default_values) {
    parsed_source source("const char c = char(5); enum e { a = i32('a'), b, c = i32(::c), d = i32(char(0xD800)) } enum u8 small { x = u8('€') }");
    ASSERT_EQ(source.describe_errors(), "");
    const auto &entries = source.context.get_program_structure().get_type_definition("e")->enum_entries;
    ASSERT_EQ(entries.size(), 4);
    EXPECT_EQ(entries[0].value, 97);
    EXPECT_EQ(entries[1].value, 98);
    EXPECT_EQ(entries[2].value, 5);
    EXPECT_EQ(entries[3].value, 0xFFFD);
    EXPECT_EQ(source.context.get_program_structure().get_type_definition("small")->enum_entries[0].value, 172);

    expect_errors("enum e { a = char(5) }", error("1:14", "Expected a constant expression with an integer value."));
    expect_errors("const char k = 'b'; enum e { a = k }", error("1:34", "Expected a constant expression with an integer value."));
    expect_errors("enum e { a = 97 } func f() { e(i32('a')); e(i32('b')); }", error("1:43", "No name of the enum `e` has the value 98."));

    expect_errors("const char k = 'b'; func g(char a = char(233), i32 b = i32('a'), i32 c = i32(k), u8 d = u8('€'), string s = \"x\" + char(233)) { } struct s { char a = char(98); i32 b = i32(k); }", "");
    expect_errors("i32 n = 1; func g(char a = char(n)) { }", error("1:33", not_constant));
}

//see /docs/compiler/type-checker.md#constant-strings
TEST(constants, converted_characters_in_a_text) {
    for (const auto &[expression, code, expected] : std::vector<std::tuple<std::string_view, std::string_view, std::string_view>>{
        {"\"x\" + char(233)", "", "\"xé\""},
        {"char(233) + \"x\" + char(0xD800)", "", "\"éx\uFFFD\""},
        {"\"x\" + c", "const char c = char(0x1F600);", "\"x😀\""},
        {"\"x\" + i32(c)", "const char c = 'b';", "\"x98\""},
        {"s", "const string s = \"x\" + char(233);", "\"xé\""},
        {"s", "const string s = char(233);", "\"é\""},
        {"s", "const i32 n = 98; const string s = \"x\" + char(n) + char(n + 1);", "\"xbc\""}
    }) {
        SCOPED_TRACE(std::string(code) + " " + std::string(expression));
        EXPECT_EQ(evaluate_string(expression, code), expected);
    }

    EXPECT_EQ(evaluate_string("\"x\" + char(n)"), not_known("3:12", "n"));
}

//see /docs/language/generics/using-parameters.md#sizes-that-depend-on-a-generic-parameter
TEST(constants, characters_in_generic_code) {
    parsed_source source("struct box<T> { u8[i32(char(sizeof(T))) + i32('a')] x; } func f(box<i16> a) { }");
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_type(source.context.get_program_structure().get_type_definition("box<i16>")->fields.at(0).type_declaration), "u8[99]");

    expect_errors("func g<T>() { const char c = char(98); u8[i32(c)] a; }", "");
    expect_errors("func g<T>() { u8[char(sizeof(T))] a; }", error("1:18", "Expected an integer."));
}

//the initial value is an error of its own, but the constant can still be used
TEST(constants, character_with_an_invalid_value) {
    for (const std::string_view value : {"\"abc\"", "5", "1.5", "true", "1 + 2", "null", "0xFFFFFFFFFF", "u8(5)", "\"a\" + 5", "char(1.5)", "char(true)"}) {
        for (const std::string_view use : {"u8[i32(c)] a;", "const string s = \"x\" + c;", "char d = c;", "enum e { a = i32(c) }", "func f(i32[3] a) { a[i32(c)]; }", "func f(string s = \"x\" + c) { }"}) {
            SCOPED_TRACE(std::string(value) + " " + std::string(use));
            const analyzed_source source(shade::cstring(("const char c = " + std::string(value) + "; " + std::string(use)).c_str()));
            EXPECT_TRUE(source.has_only_errors_with_position()) << source.describe_errors();
        }
    }
}
