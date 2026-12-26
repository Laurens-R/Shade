//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <gtest/gtest.h>

#include <compiler/frontend/analysis/analysis_context.hpp>
#include <compiler/frontend/meta/function_definition.hpp>

#include "../parser/parsed_source.hpp"

TEST(analysis_context, errors_in_the_order_of_the_source_without_repeats) {
    parsed_source source("func f() { }");
    shade::analysis_context context(source.context);
    context.add_error({.line = 3, .column = 1}, "second");
    context.add_error({.line = 1, .column = 9}, "first");
    context.add_error({.line = 3, .column = 1}, "second");
    EXPECT_EQ(source.describe_errors(), "");

    auto *const function = source.get_function("f");
    context.log_errors(*function);
    EXPECT_EQ(source.describe_errors(), "1:9 first\n3:1 second\n");
    EXPECT_TRUE(function->has_errors);

    //the errors belong to one function
    context.log_errors(*function);
    EXPECT_EQ(source.context.get_errors().size(), 2);
}

TEST(analysis_context, function_without_errors_is_not_marked) {
    parsed_source source("func f() { }");
    shade::analysis_context(source.context).log_errors(*source.get_function("f"));
    EXPECT_FALSE(source.get_function("f")->has_errors);
}

TEST(analysis_context, errors_in_an_instance_are_reported_at_the_place_of_use) {
    parsed_source source("struct box<T> { func a() { b(); } func b() { ref func() g := () { }; } }\nfunc c<T>(T x) { }\nfunc f() {\n    box<u8> x;\n    x.a();\n    c<i32>(1);\n}");
    ASSERT_EQ(source.describe_errors(), "");
    shade::analysis_context context(source.context);

    context.add_error({.line = 1, .column = 40}, "Wrong.");
    context.log_errors(*source.get_function("box<u8>::b"));
    context.add_error({.line = 2, .column = 5}, "Wrong.");
    context.log_errors(*source.get_function("c<i32>"));

    //a lambda is reported where the instance around it is used
    auto *const lambda = source.get_function("box<u8>::b")->ast->front().get_child_node(0).get_child_node(1).related_function_definition;
    context.add_error({.line = 1, .column = 65}, "Wrong.");
    context.log_errors(*lambda);

    EXPECT_EQ(source.describe_errors(), "5:7 `box<u8>::b` cannot be used: Wrong (1:40).\n6:5 `c<i32>` cannot be used: Wrong (2:5).\n5:7 `box<u8>::b` cannot be used: Wrong (1:65).\n");
}

TEST(analysis_context, error_in_a_lambda_marks_the_code_around_it) {
    parsed_source source("func f() { ref func() g := () { ref func() h := () { }; }; } func other() { } module m { ref func() k := () { }; }");
    ASSERT_EQ(source.describe_errors(), "");
    shade::analysis_context context(source.context);
    const auto get_lambda = [](const shade::ast_node &definition) { return definition.get_child_node(0).get_child_node(1).related_function_definition; };

    auto *const outer_lambda = get_lambda(source.get_function("f")->ast->front());
    auto *const inner_lambda = get_lambda(outer_lambda->ast->front());
    context.add_error({.line = 1, .column = 50}, "Wrong.");
    context.log_errors(*inner_lambda);
    EXPECT_TRUE(inner_lambda->has_errors);
    EXPECT_TRUE(outer_lambda->has_errors);
    EXPECT_TRUE(source.get_function("f")->has_errors);
    EXPECT_FALSE(source.get_function("other")->has_errors);
    EXPECT_FALSE(source.get_module("")->has_errors);

    context.add_error({.line = 1, .column = 100}, "Wrong.");
    context.log_errors(*get_lambda(source.get_module("m")->ast->front()));
    EXPECT_TRUE(source.get_module("m")->has_errors);
}
