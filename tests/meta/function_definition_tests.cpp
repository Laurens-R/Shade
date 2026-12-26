//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include <array>
#include <cstddef>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/compiler_exception.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/module_definition.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <compiler/frontend/meta/type_expression.hpp>
#include <compiler/frontend/meta/variable_definition.hpp>

using shade::primitive_types;
using shade::type_definition;

static void add_variable(auto &owner, const std::string_view name, const shade::type_expression &type) {
    const shade::variable_definition variable{.name = name, .type_declaration = type};
    owner.add_variable(variable);
}

/// Adds variables of different sizes to a function or module, and checks that none of them share memory.
static void expect_variables_without_overlap(auto &owner) {
    auto u8_type = type_definition::get_for_primitive_type(primitive_types::u8);
    auto i64_type = type_definition::get_for_primitive_type(primitive_types::i64);
    auto string_type = type_definition::get_for_primitive_type(primitive_types::string);

    //the size of each variable, in the order in which they are added
    constexpr std::array<size_t, 9> expected_sizes = {8, 1, 16, 1, 16, 40, 16, 8, 1};
    add_variable(owner, "number", {.type = &i64_type});
    add_variable(owner, "small", {.type = &u8_type});
    add_variable(owner, "text", {.type = &string_type});
    add_variable(owner, "other_small", {.type = &u8_type});
    add_variable(owner, "reference", {.type = &u8_type, .is_ref = true});
    add_variable(owner, "fixed_array", {.type = &i64_type, .array_parts = {{.size = 5}}});
    add_variable(owner, "dynamic_array", {.type = &u8_type, .array_parts = {{.is_dynamic = true}}});
    add_variable(owner, "pointer", {.type = &u8_type, .pointer_count = 1});
    add_variable(owner, "last", {.type = &u8_type});

    ASSERT_EQ(owner.variables.size(), expected_sizes.size());
    EXPECT_EQ(owner.variables[0].offset, 0);

    for (size_t index = 1; index < owner.variables.size(); ++index) {
        const auto &previous = owner.variables[index - 1];
        EXPECT_GE(owner.variables[index].offset, previous.offset + expected_sizes[index - 1]) << owner.variables[index].name.to_c_string();
    }
}

TEST(function_definition, create) {
    const auto function = shade::function_definition::create("m::a::f", true);
    EXPECT_EQ(function.name, "f");
    EXPECT_EQ(function.parent_path, "m::a");
    EXPECT_EQ(function.full_path, "m::a::f");
    EXPECT_TRUE(function.is_method);
    EXPECT_FALSE(function.has_return_type);

    EXPECT_TRUE(shade::function_definition::create("f", false).parent_path.is_empty());
}

TEST(function_definition, variables_do_not_overlap) {
    auto function = shade::function_definition::create("f", false);
    expect_variables_without_overlap(function);
}

TEST(module_definition, variables_do_not_overlap) {
    shade::module_definition module;
    expect_variables_without_overlap(module);
}

//also for the first variable, because the next one needs its size
TEST(function_definition, variable_without_a_type) {
    auto function = shade::function_definition::create("f", false);
    EXPECT_THROW(add_variable(function, "a", {}), shade::compiler_exception);
    EXPECT_TRUE(function.variables.empty());

    shade::module_definition module;
    EXPECT_THROW(add_variable(module, "a", {}), shade::compiler_exception);
    EXPECT_TRUE(module.variables.empty());
}

TEST(function_definition, hidden_variables_are_not_found) {
    auto type = type_definition::get_for_primitive_type(primitive_types::i32);
    auto function = shade::function_definition::create("f", false);
    add_variable(function, "outer", {.type = &type});
    add_variable(function, "inner", {.type = &type});

    function.hide_variables_from(1);
    EXPECT_NE(function.find_variable("outer"), nullptr);
    EXPECT_EQ(function.find_variable("inner"), nullptr);

    //the name can be used again, and then means the new variable
    add_variable(function, "inner", {.type = &type});
    EXPECT_EQ(function.find_variable("inner"), &function.variables[2]);

    //there is nothing to hide after the last variable
    function.hide_variables_from(function.variables.size());
    function.hide_variables_from(100);
    EXPECT_NE(function.find_variable("inner"), nullptr);
}

TEST(function_definition, find_argument) {
    auto type = type_definition::get_for_primitive_type(primitive_types::i32);
    auto function = shade::function_definition::create("f", false);
    EXPECT_EQ(function.find_argument("a"), nullptr);

    function.arguments.push_back({.name = "a", .type = {.type = &type}});
    EXPECT_EQ(function.find_argument("a"), &function.arguments[0]);
    EXPECT_EQ(function.find_argument("b"), nullptr);
}

TEST(type_expression, default_values) {
    const shade::type_expression type;
    EXPECT_EQ(type.type, nullptr);
    EXPECT_EQ(type.token_index_from, 0);
    EXPECT_EQ(type.token_index_to, 0);
}
