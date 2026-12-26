//
// Created by Laurens Ruijtenberg on 21/12/2026.
//

#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/ast/ast_node.hpp>
#include <compiler/frontend/meta/definition_builder.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/generated_origin.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <compiler/frontend/parser/parsing/error_marker.hpp>
#include <compiler/frontend/parser/parsing/function_parser.hpp>

#include "parsed_source.hpp"

using shade::definition_builder;

/// A generated struct with a method, that belongs to a function in the source.
struct generated_code {
    parsed_source source;
    shade::function_definition *surrounding_function;
    definition_builder builder;
    shade::type_definition &type;
    shade::function_definition &method;

    generated_code(const std::string_view code, const std::string_view function_path)
        : source(code), surrounding_function(source.get_function(function_path)), builder(source.context.get_program_structure()),
          type(builder.create_struct({.kind = shade::generated_kind::lambda, .position = {.line = 1, .column = 1}, .surrounding_function = surrounding_function}, *surrounding_function->related_module)),
          method(builder.add_method(type, "call", {}, {})) {}

    /// Parses the body of the surrounding function again, as the body of the generated method.
    void parse_body() {
        shade::function_parser::parse_body(source.tokens, *surrounding_function->related_token_capture, source.context, method);
    }
};

//see /docs/compiler/generated-definitions.md#bodies
TEST(generated_definitions, body_uses_the_fields) {
    generated_code generated("func f(i32 total) { total = 1; }", "f");
    const auto &field = definition_builder::add_field(generated.type, "total", generated.surrounding_function->arguments.front().type);
    generated.parse_body();
    definition_builder::add_field(generated.type, "other", field.type_declaration);

    EXPECT_EQ(generated.source.describe_errors(), "");
    EXPECT_EQ(describe_function(&generated.method), "(= total 1)");
    EXPECT_EQ(generated.method.ast->front().get_child_node(0).related_type_expression, &field.type_declaration);
}

//see /docs/compiler/generated-definitions.md#access-to-private-members
TEST(generated_definitions, body_uses_private_members) {
    generated_code generated("struct s { private i32 x; private constructor(i32 a) { } private func g() { } func f(ref s other) { s a = s(1); a.x = 1; a.g(); } }", "s::f");
    generated.parse_body();
    EXPECT_EQ(generated.source.describe_errors(), "");

    generated_code with_list("struct s { private i32 x; func f() { s a = { x = 1 }; } }", "s::f");
    with_list.parse_body();
    EXPECT_EQ(with_list.source.describe_errors(), "");
    EXPECT_EQ(describe_function(&with_list.method), "(define a (= a s{(= x 1)}))");
}

//see /docs/compiler/generated-definitions.md#generic-code
TEST(generated_definitions, body_uses_generic_parameters) {
    const std::string_view code = "struct box<T> { private T x; func f(i32 y) { T a; box<T> b = { x = a }; } } func g(box<i32> c) { c.f(1); }";

    generated_code in_template(code, "box::f");
    in_template.parse_body();
    EXPECT_EQ(in_template.source.describe_errors(), "");
    ASSERT_EQ(in_template.method.variables.size(), 2);
    EXPECT_EQ(describe_type(in_template.method.variables[0].type_declaration), "T");

    generated_code in_instance(code, "box<i32>::f");
    in_instance.parse_body();
    EXPECT_EQ(in_instance.source.describe_errors(), "");
    ASSERT_EQ(in_instance.method.variables.size(), 2);
    EXPECT_EQ(describe_type(in_instance.method.variables[0].type_declaration), "i32");
    EXPECT_EQ(describe_type(in_instance.method.variables[1].type_declaration), "box<i32>");
}

//see /docs/compiler/generated-definitions.md#errors
TEST(generated_definitions, errors) {
    const auto mark_all = [](generated_code &generated) {
        shade::error_marker::mark_all({}, generated.source.tokens, generated.source.context);
    };

    generated_code with_error("func f() { missing; } func g() { }", "f");
    auto &nested_type = with_error.builder.create_struct({.kind = shade::generated_kind::lambda, .position = {.line = 2, .column = 1}, .surrounding_function = &with_error.method}, *with_error.method.related_module);
    const auto &nested_method = with_error.builder.add_method(nested_type, "call", {}, {});
    mark_all(with_error);
    EXPECT_TRUE(with_error.type.has_errors);
    EXPECT_TRUE(with_error.method.has_errors);
    EXPECT_TRUE(nested_type.has_errors);
    EXPECT_TRUE(nested_method.has_errors);

    generated_code without_error("func f() { missing; } func g() { }", "g");
    mark_all(without_error);
    EXPECT_FALSE(without_error.type.has_errors);
    EXPECT_FALSE(without_error.method.has_errors);

    //a module-level statement has no surrounding function, so the mark of its module is used
    parsed_source source("module m { missing; } module n { }");
    definition_builder builder(source.context.get_program_structure());
    const auto &in_module = builder.create_struct({.kind = shade::generated_kind::lambda, .position = {.line = 1, .column = 1}}, *source.get_module("m"));
    const auto &in_other_module = builder.create_struct({.kind = shade::generated_kind::lambda, .position = {.line = 1, .column = 1}}, *source.get_module("n"));
    shade::error_marker::mark_all({}, source.tokens, source.context);
    EXPECT_TRUE(in_module.has_errors);
    EXPECT_FALSE(in_other_module.has_errors);
}
