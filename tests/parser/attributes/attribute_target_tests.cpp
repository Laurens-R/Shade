//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <array>

#include <gtest/gtest.h>

#include <compiler/frontend/parser/parsing/attributes/attribute_target.hpp>

using shade::attribute_target;

//see /docs/compiler/parser/attributes.md#targets
TEST(attribute_targets, description_for_errors) {
    EXPECT_EQ(shade::describe_targets(std::array{attribute_target::function}), "a function in a module");
    EXPECT_EQ(shade::describe_targets(std::array{attribute_target::function, attribute_target::method}), "a function in a module or a method");
    EXPECT_EQ(shade::describe_targets(std::array{attribute_target::struct_type, attribute_target::enum_type, attribute_target::field}), "a struct, an enum or a field");
    EXPECT_EQ(shade::describe_targets(std::array{attribute_target::constructor, attribute_target::destructor, attribute_target::module_variable, attribute_target::module}), "a constructor, a destructor, a variable of a module or a module");
}

TEST(attribute_targets, subject_for_errors) {
    EXPECT_EQ(shade::get_subject(attribute_target::function), "A function");
    EXPECT_EQ(shade::get_subject(attribute_target::enum_type), "An enum");
    EXPECT_EQ(shade::get_subject(attribute_target::module), "A module");
}
