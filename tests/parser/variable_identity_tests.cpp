//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/ast/variable_identity.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/module_definition.hpp>
#include <compiler/frontend/meta/source_position.hpp>

#include "parsed_source.hpp"

static std::string describe_identity(const shade::variable_identity &identity) {
    const auto index = std::to_string(identity.index);

    switch (identity.kind) {
        case shade::variable_kind::none: return "none";
        case shade::variable_kind::parameter: return "parameter " + index;
        case shade::variable_kind::local: return "local " + index;
        case shade::variable_kind::field: return "field " + index;
        case shade::variable_kind::module: return "module " + std::string(identity.related_module->full_path.to_c_string()) + " " + index;
    }

    return "<unknown>";
}

/// Adds every variable in a node, such as `x: local 0;`. The node itself comes first, then its children, and then its arguments.
static void add_identities(const shade::ast_node &node, std::string &result) {
    using shade::ast_node_types;

    if (node.type == ast_node_types::variable_reference || node.type == ast_node_types::variable_definition || node.type == ast_node_types::member_access) {
        result += (result.empty() ? "" : " ") + std::string(node.value.to_c_string()) + ": " + describe_identity(node.variable) + ";";
    } else {
        EXPECT_EQ(node.variable.kind, shade::variable_kind::none);
    }

    for (size_t index = 0; index < node.get_child_node_count(); ++index) {
        add_identities(node.get_child_node(index), result);
    }

    for (size_t index = 0; index < node.get_argument_node_count(); ++index) {
        add_identities(node.get_argument_node(index), result);
    }
}

static std::string describe_identities(const auto *const definition) {
    if (definition == nullptr || definition->ast == nullptr) {
        return "<no body>";
    }

    std::string result;

    for (const auto &node : *definition->ast) {
        add_identities(node, result);
    }

    return result;
}

static void expect_identities(const std::string_view code, const std::string_view function_path, const std::string_view identities) {
    SCOPED_TRACE(code);
    parsed_source source(code);
    EXPECT_EQ(source.describe_errors(), "");
    EXPECT_EQ(describe_identities(source.get_function(function_path)), identities);
}

TEST(variable_identity, same_name_in_different_blocks) {
    expect_identities("func f(i32 a) { { i32 x = a; } { i32 x = 2; x = 3; } }", "f",
                      "x: local 0; x: local 0; a: parameter 0; x: local 1; x: local 1; x: local 1;");
}

TEST(variable_identity, parameters_and_inferred_variables) {
    expect_identities("func f(i32 a, i32 b) { var x = b; x = a; }", "f", "x: local 0; x: local 0; b: parameter 1; x: local 0; a: parameter 0;");
}

TEST(variable_identity, foreach_variable) {
    expect_identities("func f(i32[] items) { foreach (var x in items) { x = 1; } foreach (i32 x in items) { x = 1; } }", "f",
                      "x: local 0; x: local 0; items: parameter 0; x: local 1; x: local 1; items: parameter 0;");
}

TEST(variable_identity, fields) {
    expect_identities("struct p { i32 x; i32 y; func set(ref p other) { y = other.x; this.x = y; } }", "p::set",
                      "y: field 1; x: field 0; other: parameter 0; x: field 0; y: field 1;");
}

TEST(variable_identity, fields_in_an_initializer_list) {
    expect_identities("struct p { i32 x; i32 y; } func f() { p a = { y = 1, x = 2 }; }", "f", "a: local 0; a: local 0; y: field 1; x: field 0;");
}

TEST(variable_identity, variables_of_modules) {
    constexpr std::string_view code = "i32 a = 1; module m { i32 b = 2; i32 c = 3; } if (a > 0) { i32 d = m::c; } func f() { m::c = a; }";
    expect_identities(code, "f", "c: module m 1; a: module  0;");

    parsed_source source(code);
    EXPECT_EQ(describe_identities(source.get_module("")), "a: module  0; a: module  0; d: module  1; d: module  1; c: module m 1; a: module  0;");
}

TEST(variable_identity, captured_variables) {
    parsed_source source("func f(i32 a, i32 b) { ref func() g := [a, ref b]() { b = a; }; }");
    ASSERT_EQ(source.describe_errors(), "");

    //the first field of a lambda is the release address
    const auto *const function = source.get_function("f");
    ASSERT_NE(function, nullptr);
    EXPECT_EQ(describe_identities(function), "g: local 0; g: local 0; a: field 1; a: parameter 0; b: field 2; b: parameter 1;");

    const auto &lambda = function->ast->front().get_child_node(0).get_child_node(1);
    ASSERT_EQ(lambda.type, shade::ast_node_types::lambda);
    EXPECT_EQ(describe_identities(lambda.related_function_definition), "b: field 2; a: field 1;");
}

TEST(variable_identity, field_of_the_struct_around_a_lambda) {
    parsed_source source("struct p { i32 x; i32 y; func g() { ref func() h := () { y = 1; }; } }");
    ASSERT_EQ(source.describe_errors(), "");

    const auto &lambda = source.get_function("p::g")->ast->front().get_child_node(0).get_child_node(1);
    ASSERT_EQ(lambda.type, shade::ast_node_types::lambda);
    EXPECT_EQ(describe_identities(lambda.related_function_definition), "y: field 1;");
}

TEST(variable_identity, instance_of_a_generic_struct) {
    expect_identities("struct box<T> { i32 count; T value; func get() -> T { T x = value; return x; } } func f() { box<u8> b; b.get(); }", "box<u8>::get",
                      "x: local 0; x: local 0; value: field 1; x: local 0;");
}

TEST(function_positions, end_of_body) {
    parsed_source source("func f() {\n}\nstruct p {\n    constructor() {\n        f();\n    }\n}\nfunc g() {\n    ref func() h := () {\n    };\n}");
    ASSERT_EQ(source.describe_errors(), "");

    EXPECT_EQ(source.get_function("f")->end_of_body, (shade::source_position{.line = 2, .column = 1}));
    EXPECT_EQ(source.get_function("p::constructor")->end_of_body, (shade::source_position{.line = 6, .column = 5}));

    const auto &lambda = source.get_function("g")->ast->front().get_child_node(0).get_child_node(1);
    ASSERT_EQ(lambda.type, shade::ast_node_types::lambda);
    EXPECT_EQ(lambda.related_function_definition->end_of_body, (shade::source_position{.line = 10, .column = 5}));
}

TEST(function_positions, first_use_of_an_instance) {
    parsed_source source("struct box<T> {\n    func a() { b(); }\n    func b() { }\n}\nfunc g<T>(T x) { }\nfunc f() {\n    box<u8> x;\n    x.a();\n    x.a();\n    g<i32>(1);\n}");
    ASSERT_EQ(source.describe_errors(), "");

    //the first use is always outside generic code
    EXPECT_EQ(source.get_function("box<u8>::a")->first_use.line, 8);
    EXPECT_EQ(source.get_function("box<u8>::b")->first_use.line, 8);
    EXPECT_EQ(source.get_function("g<i32>")->first_use.line, 10);
    EXPECT_EQ(source.get_function("f")->first_use, shade::source_position{});
}
