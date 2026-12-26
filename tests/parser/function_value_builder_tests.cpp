//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/generated_origin.hpp>
#include <compiler/frontend/meta/program_structure.hpp>

#include "../analysis/analyzed_source.hpp"

//see /docs/compiler/code-generation/functions-as-values.md#external-functions
namespace {
    const std::string c_function = "@external_c(library = \"a\") ref func ";
    const std::string host_function = "@external_host func ";

    size_t count_generated_functions(parsed_source &source) {
        return static_cast<size_t>(std::ranges::count_if(source.context.get_program_structure().get_functions(), &shade::function_definition::is_external_function_value));
    }

    /// Expects this body of the function around `f`, for a source in which `f` is used as a value.
    void expect_body(const std::string &code, const std::string_view parameters, const std::string_view body) {
        SCOPED_TRACE(code);
        analyzed_source source(shade::cstring(code + "\nfunc test() { var value := f; }"));
        ASSERT_EQ(source.describe_errors(), "");
        const auto *const function = source.get_function("<value of f>");
        ASSERT_NE(function, nullptr);
        EXPECT_EQ(describe_function(function), body);
        std::string types;

        for (const auto &argument : function->arguments) {
            types += (types.empty() ? "" : ", ") + describe_type(argument.type) + " " + argument.name.to_std_string();
        }

        EXPECT_EQ(types, parameters);
    }

    std::string get_fixed_array_error(const std::string_view position, const std::string_view type) {
        return std::string(position) + " `f` has a parameter with a fixed array, and C would only change a copy of it in a call through a value. Declare the parameter as a `" + std::string(type) + "`, which is the same for C.\n";
    }
}

TEST(function_value_builder, function_around_an_external_one) {
    analyzed_source source("module m {\n@external_c(library = \"a\")\nref func abs(i32 value) -> i32; }\nfunc test() { ref func(i32) -> i32 f := m::abs; }");
    ASSERT_EQ(source.describe_errors(), "");

    auto *const external_function = source.get_function("m::abs");
    const auto *const function = source.get_function("m::<value of m::abs>");
    ASSERT_NE(function, nullptr);
    EXPECT_EQ(external_function->value_function, function);
    EXPECT_TRUE(function->is_external_function_value());
    EXPECT_FALSE(external_function->is_external_function_value());
    EXPECT_FALSE(function->is_lambda());
    EXPECT_FALSE(function->is_external);
    EXPECT_EQ(function->related_module, source.get_module("m"));
    EXPECT_EQ(describe_function(function), "(return abs[value])");
    EXPECT_EQ(describe_type(function->get_type()), "ref func(i32) -> i32");
    EXPECT_EQ(function->ast->front().get_child_node(1).related_function_definition, external_function);

    const auto &origin = *function->generated_from;
    EXPECT_EQ(origin.kind, shade::generated_kind::external_function_value);
    EXPECT_EQ(origin.position, (shade::source_position{.line = 3, .column = 10}));
    EXPECT_EQ(function->end_of_body, origin.position);
    EXPECT_EQ(origin.surrounding_function, nullptr);
    EXPECT_EQ(origin.external_function, external_function);

    //the value has the name in the source, and refers to the generated function
    const auto &value = source.get_function("test")->ast->front().get_child_node(0).get_child_node(1);
    EXPECT_EQ(describe_node(value), "abs");
    EXPECT_EQ(value.related_function_definition, function);
    EXPECT_EQ(describe_type_of(value), "ref func(i32) -> i32");
}

TEST(function_value_builder, only_made_once_and_if_it_is_needed) {
    analyzed_source source(shade::cstring(c_function + "abs(i32 value) -> i32; " + c_function + "called(i32 value); " + host_function + "draw(); ref func(i32) -> i32 a := abs;\n"
                                         "module m { ref func(i32) -> i32 b := abs; func get() -> ref func(i32) -> i32 { return abs; } } struct s { func test() -> bool { return abs :== abs; } }\n"
                                         "func call<T>(T x) -> bool { var f := abs; return (() -> bool { return abs :== f; })(); } call(1); call(true); called(1); draw();"));
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(count_generated_functions(source), 1);
    EXPECT_EQ(source.get_function("called")->value_function, nullptr);
    EXPECT_EQ(source.get_function("draw")->value_function, nullptr);
    EXPECT_EQ(source.get_function("call<i64>")->ast->front().get_child_node(0).get_child_node(1).related_function_definition, source.get_function("abs")->value_function);
    EXPECT_FALSE(source.get_function("abs")->value_function->is_generic());
}

//one that is only used by a template that nothing uses
TEST(function_value_builder, value_in_a_template) {
    analyzed_source source(shade::cstring(c_function + "abs(i32 value) -> i32; func call<T>(T x) { var f := abs; }"));
    ASSERT_EQ(source.describe_errors(), "");
    EXPECT_EQ(count_generated_functions(source), 1);
}

TEST(function_value_builder, bodies) {
    expect_body(c_function + "f();", "", "f[]");
    expect_body(c_function + "f(i32 a = 5, const u8 b = 6) -> ptr u8;", "i32 a, const u8 b", "(return f[a b])");
    //C does not release anything
    expect_body(c_function + "f(string a, ref i32 b, i32[] c);", "string a, ref i32 b, i32[] c", "f[a b c]");
    //what must be released goes to the host. A constant cannot be moved.
    expect_body("struct item { string s; } struct file { destructor() { } } struct plain { i32[2] x; }\n" + host_function + "f(i32 a, const string b, item c, owned ref file d, file e, string[2] f, owned i32[] g, owned ref func() h);",
                "i32 a, string b, item c, owned ref file d, file e, string[2] f, owned i32[] g, owned ref func() h", "f[a (<- b) (<- c) (<- d) (<- e) (<- f) (<- g) (<- h)]");
    expect_body("struct plain { i32[2] x; }\n" + host_function + "f(ref string a, const ref string[2] b, string[] c, plain d, i32[3] e, ref func() g, ptr i32 h) -> string;", "ref string a, const ref string[2] b, string[] c, plain d, i32[3] e, ref func() g, ptr i32 h", "(return f[a b c d e g h])");
}

//see /docs/language/functions.md#errors: C function with a `T[n]` as a value
TEST(function_value_builder, fixed_arrays_for_c) {
    const std::string declaration = c_function + "f(i32 a, i32[3] b);\n";
    const std::string get_type = "func identity<T>(T x) -> T { return x; } func g() { }\nfunc test(bool c, i32[3] numbers) {\n";
    const auto expect_error = [&](const std::string_view statements, const size_t column) {
        expect_analysis_errors(declaration + get_type + std::string(statements) + " }", get_fixed_array_error("4:" + std::to_string(column), "i32[]"));
    };

    expect_error("var x := f;", 10);
    expect_error("ref func(i32, i32[3]) x := f;", 28);
    expect_error("ref func(i32, i32[3]) x; x <- f;", 31);
    expect_error("bool x = f :== null;", 10);
    expect_error("bool x = null !== f;", 19);
    expect_error("identity<ref func(i32, i32[3])>(f);", 33);
    expect_error("var x := c ? f : null;", 14);
    expect_error("if (f) { }", 5);
    expect_error("(f)(1, numbers);", 2);
    expect_error("(ref func(i32, i32[3]))[1] x = { f };", 34);
    expect_analysis_errors(declaration + get_type + "f(1, numbers); }", "");

    //also in generic code, where it is reported once
    expect_analysis_errors(declaration + "func test<T>(T x) { var y := f; } test(1); test(true);", get_fixed_array_error("2:30", "i32[]"));

    //the type in the message can be used in the declaration
    expect_analysis_errors(c_function + "f(const u8[2][4] b);\nvar x := f;", get_fixed_array_error("2:10", "const u8[][4]"));
    expect_analysis_errors(c_function + "f(const ptr u8[2] b);\nvar x := f;", get_fixed_array_error("2:10", "const ptr u8[]"));
    expect_analysis_errors(c_function + "f(const u8[][4] b);\nvar x := f;", "");
    expect_analysis_errors(c_function + "f(const ptr u8[] b);\nvar x := f;", "");
}

TEST(function_value_builder, fixed_arrays_that_are_allowed) {
    //C receives a copy of the struct in an ordinary call too
    expect_analysis_errors("struct s { i32[3] x; } " + c_function + "f(s a, i32[] b, ref s c, ptr s d) -> s;\nvar x := f;", "");
    expect_analysis_errors(host_function + "f(i32[3] a) -> i32[3];\nvar x := f;", "");
}

TEST(function_value_builder, other_errors) {
    expect_analysis_errors(c_function + "f(i32[3] a, ...);\nvar x := f;", "2:10 `f` has variable arguments, so it can only be called, and not be used as a value.\n");
    expect_analysis_errors(c_function + "f(i32[3] a); " + c_function + "f(i64 a);\nvar x := f;", "2:10 Several functions have this name, so it cannot be used as a value. Use a lambda that calls the right one.\n");
}

//a default value is parsed before the bodies. It follows the same rules as with a function in Shade.
TEST(function_value_builder, default_values) {
    for (const std::string_view use : {"struct s { ref func(i32) -> i32 callback := f; }", "func g(ref func(i32) -> i32 callback := f) { }", "func g(ref func(i32) -> i32 callback = f) { }", "struct s { i32 a = f; }"}) {
        SCOPED_TRACE(use);
        const analyzed_source ordinary(shade::cstring("func f(i32 value) -> i32 { return value; }\n" + std::string(use)));
        const analyzed_source external(shade::cstring(c_function + "f(i32 value) -> i32;\n" + std::string(use)));
        EXPECT_EQ(external.describe_errors(), ordinary.describe_errors());
        EXPECT_NE(external.describe_errors().find("Expected a constant expression."), std::string::npos);
        EXPECT_EQ(external.context.get_errors().size(), 1);
    }
}

//what is wrong with the declaration is only reported there
TEST(function_value_builder, declaration_with_an_error) {
    for (const auto &code : {c_function + "f(char a);", c_function + "f(owned ref i32 a);", c_function + "f(string[3] a);", c_function + "f(missing a);", c_function + "f(i32 a) -> string;", std::string("@external_c(library = \"a\") func f(i32 a) -> i32;"), std::string("func f(i32 a) -> i32;"), std::string("@external_c(name = \"a\") ref func f(string a);")}) {
        SCOPED_TRACE(code);
        analyzed_source source(shade::cstring(code + "\nfunc test() { var x := f; }"));
        EXPECT_GE(source.context.get_errors().size(), 1);
        EXPECT_TRUE(std::ranges::all_of(source.context.get_errors(), [](const shade::diagnostic &error) { return error.position.line == 1; })) << source.describe_errors();

        if (const auto *const function = source.get_function("<value of f>")) {
            EXPECT_TRUE(function->has_errors);
        }
    }
}

TEST(function_value_builder, error_in_another_part_of_the_module) {
    analyzed_source source(shade::cstring(c_function + "f(i32 a);\nmissing();\nfunc test() { var y := f; }"));
    EXPECT_EQ(source.context.get_errors().size(), 1);
    EXPECT_FALSE(source.get_function("<value of f>")->has_errors);
}
