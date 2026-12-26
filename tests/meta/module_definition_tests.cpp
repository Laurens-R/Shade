//
// Created by Laurens Ruijtenberg on 14/09/2026.
//
#include <utility>

#include <gtest/gtest.h>

#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/module_definition.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <compiler/frontend/meta/variable_definition.hpp>

TEST(module_definition, modules) {
    shade::module_definition global_module("a", "a");
    global_module.add_child_module("a::b");
    global_module.add_child_module("a::c");
    global_module.add_child_module("a::b::d");
    global_module.add_child_module("a::c::e");

    const auto *found_module = global_module.find_namespace_by_absolute_path("a::c::e");

    ASSERT_NE(found_module, nullptr);
    ASSERT_EQ(found_module->full_path, "a::c::e");
    ASSERT_EQ(found_module->name, "e");
}

TEST(module_definition, global_function) {
    shade::module_definition global_module("a", "a");
    const shade::function_definition f1 = shade::function_definition::create("a::f1", false);
    global_module.add_child_function(f1);

    const auto *found_function = global_module.find_function_by_absolute_path("a::f1");

    ASSERT_NE(found_function, nullptr);
    ASSERT_EQ(found_function->full_path, "a::f1");
    ASSERT_EQ(found_function->name, "f1");
}

TEST(module_definition, global_struct) {
    shade::module_definition global_module("a", "a");
    const shade::type_definition s1 = shade::type_definition::create("a::s1");
    global_module.add_child_type(s1);

    const auto *found_struct = global_module.find_type_by_absolute_path("a::s1");

    ASSERT_NE(found_struct, nullptr);
    ASSERT_EQ(found_struct->full_path, "a::s1");
    ASSERT_EQ(found_struct->name, "s1");
}

TEST(module_definition, combined) {
    shade::module_definition global_module("a", "a");
    global_module.add_child_module("a::b");
    global_module.add_child_module("a::c");

    const shade::function_definition f1 = shade::function_definition::create("a::b::f1", false);
    global_module.add_child_function(f1);

    const shade::type_definition s1 = shade::type_definition::create("a::c::s1");
    auto *added_type = global_module.add_child_type(s1);

    shade::function_definition f2 = shade::function_definition::create("a::c::s1::f2", true);
    f2.related_type = added_type;
    global_module.add_child_function(f2);

    ASSERT_NE(nullptr, global_module.find_namespace_by_absolute_path("a"));
    ASSERT_NE(nullptr, global_module.find_namespace_by_absolute_path("a::b"));
    ASSERT_NE(nullptr, global_module.find_namespace_by_absolute_path("a::c"));
    ASSERT_NE(nullptr, global_module.find_function_by_absolute_path("a::b::f1"));
    ASSERT_NE(nullptr, global_module.find_type_by_absolute_path("a::c::s1"));
    ASSERT_NE(nullptr, global_module.find_function_by_absolute_path("a::c::s1::f2"));
}

TEST(module_definition, definitions_in_the_global_module) {
    shade::module_definition global_module;
    auto *module = global_module.add_child_module("m");
    const auto *function = global_module.add_child_function(shade::function_definition::create("f", false));
    const auto *type = global_module.add_child_type(shade::type_definition::create("a"));

    ASSERT_NE(function, nullptr);
    ASSERT_NE(type, nullptr);
    EXPECT_EQ(function->full_path, "f");
    EXPECT_EQ(type->full_path, "a");

    //an absolute path gives the same result in every module
    for (auto *start_module : {&global_module, module}) {
        EXPECT_EQ(start_module->find_function_by_absolute_path("f"), function);
        EXPECT_EQ(start_module->find_type_by_absolute_path("a"), type);
    }
}

TEST(module_definition, variable_by_absolute_path) {
    auto type = shade::type_definition::get_for_primitive_type(shade::primitive_types::i32);
    shade::module_definition global_module;
    auto *outer = global_module.add_child_module("m");
    auto *inner = global_module.add_child_module("m::m");

    const shade::variable_definition variable{.name = "x", .type_declaration = {.type = &type}};

    for (auto *module : {&global_module, outer, inner}) {
        module->add_variable(variable);
    }

    //`m::x` is the variable in the outer module, also when it is looked up from a module with another module `m` in it
    for (auto *start_module : {&global_module, outer, inner}) {
        EXPECT_EQ(start_module->find_variable_by_absolute_path("x"), &global_module.variables[0]);
        EXPECT_EQ(start_module->find_variable_by_absolute_path("m::x"), &outer->variables[0]);
        EXPECT_EQ(start_module->find_variable_by_absolute_path("m::m::x"), &inner->variables[0]);
        EXPECT_EQ(start_module->find_variable_by_absolute_path("m::y"), nullptr);
        EXPECT_EQ(start_module->find_variable_by_absolute_path("missing::x"), nullptr);
    }
}

TEST(module_definition, relative_path_finds_the_nearest_definition) {
    shade::module_definition global_module;
    global_module.add_child_module("m");
    auto *inner = global_module.add_child_module("m::n");
    const auto *global_type = global_module.add_child_type(shade::type_definition::create("a"));
    const auto *outer_type = global_module.add_child_type(shade::type_definition::create("m::a"));

    EXPECT_EQ(inner->find_type_by_relative_path("a"), outer_type);
    EXPECT_EQ(inner->find_type_by_relative_path("::a"), global_type);
    EXPECT_EQ(inner->find_type_by_relative_path("m::a"), outer_type);
    EXPECT_EQ(inner->find_type_by_relative_path("b"), nullptr);
    EXPECT_EQ(inner->find_type_by_relative_path(""), nullptr);
    EXPECT_EQ(inner->find_namespace_by_relative_path(""), inner);
    EXPECT_EQ(inner->find_namespace_by_relative_path("n"), inner);
}

TEST(module_definition, parent_must_exist) {
    shade::module_definition global_module;
    global_module.add_child_module("m");

    EXPECT_EQ(global_module.add_child_module("missing::a"), nullptr);
    EXPECT_EQ(global_module.add_child_type(shade::type_definition::create("missing::a")), nullptr);
    EXPECT_EQ(global_module.add_child_function(shade::function_definition::create("missing::f", false)), nullptr);
    EXPECT_EQ(global_module.add_child_function(shade::function_definition::create("missing::a::f", true)), nullptr);

    //a method of a struct that does not exist is not a function of the module
    EXPECT_EQ(global_module.add_child_function(shade::function_definition::create("m::missing::f", true)), nullptr);
    EXPECT_EQ(global_module.find_function_by_absolute_path("m::f"), nullptr);
}

//the path that is given is always complete, wherever the module is added from
TEST(module_definition, module_is_added_under_its_complete_path) {
    shade::module_definition global_module;
    auto *module = global_module.add_child_module("m");
    const auto *other = module->add_child_module("other");

    ASSERT_NE(other, nullptr);
    EXPECT_EQ(global_module.find_namespace_by_absolute_path("other"), other);
    EXPECT_EQ(global_module.find_namespace_by_absolute_path("m::other"), nullptr);
}

TEST(module_definition, module_that_is_opened_again_is_the_same_module) {
    shade::module_definition global_module;
    EXPECT_EQ(global_module.add_child_module("m"), global_module.add_child_module("m"));
}

TEST(module_definition, nested_modules) {
    shade::module_definition global_module;
    const auto *outer = global_module.add_child_module("a");
    const auto *inner = global_module.add_child_module("a::b");
    const auto *other = global_module.add_child_module("b");

    EXPECT_EQ(global_module.get_parent_module(), nullptr);
    EXPECT_EQ(outer->get_parent_module(), &global_module);
    EXPECT_EQ(inner->get_parent_module(), outer);

    for (const auto *module : {&std::as_const(global_module), outer, inner, other}) {
        EXPECT_TRUE(module->is_inside(*module));
        EXPECT_TRUE(module->is_inside(global_module));
    }

    EXPECT_TRUE(inner->is_inside(*outer));
    EXPECT_FALSE(outer->is_inside(*inner));
    EXPECT_FALSE(other->is_inside(*outer));
    EXPECT_FALSE(other->is_inside(*inner));
}

TEST(module_definition, added_variable_refers_to_its_module) {
    shade::module_definition global_module;
    auto type = shade::type_definition::create("point");
    auto *module = global_module.add_child_module("m");
    module->add_variable({.name = "x", .type_declaration = {.type = &type}});

    EXPECT_EQ(module->find_variable("x")->related_module, module);
}

TEST(module_definition, added_method_refers_to_its_type) {
    shade::module_definition global_module;
    const auto *module = global_module.add_child_module("m");
    auto *type = global_module.add_child_type(shade::type_definition::create("m::a"));
    auto function = shade::function_definition::create("m::a::f", true);
    function.related_type = type;
    const auto *method = global_module.add_child_function(function);

    ASSERT_NE(method, nullptr);
    EXPECT_EQ(method->related_type, type);
    EXPECT_EQ(method->related_module, module);
    EXPECT_EQ(method->parent_path, "m::a");
    EXPECT_EQ(type->find_method("f"), method);
}

//a module and a struct can have the same path, because only structs cannot share one
TEST(module_definition, method_of_a_struct_with_the_path_of_a_module) {
    shade::module_definition global_module;
    global_module.add_child_module("a");
    auto function = shade::function_definition::create("a::f", true);
    function.related_type = global_module.add_child_type(shade::type_definition::create("a"));
    const auto *method = global_module.add_child_function(function);

    ASSERT_NE(method, nullptr);
    EXPECT_EQ(global_module.find_function_by_absolute_path("a::f"), method);
}
