//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include <algorithm>
#include <cstddef>
#include <string_view>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/compiler_exception.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/module_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <shared/utils/cstring.hpp>

using shade::function_definition;
using shade::type_definition;

TEST(program_structure, primitive_types_are_registered) {
    shade::program_structure program;

    for (const std::string_view name : {"bool", "u8", "u16", "u32", "u64", "i8", "i16", "i32", "i64", "f32", "f64", "char", "string"}) {
        const auto *type = program.get_type_definition(name);
        ASSERT_NE(type, nullptr) << name;
        EXPECT_TRUE(type->is_primitive) << name;
        EXPECT_EQ(type->related_module, program.get_global_module()) << name;
    }

    //also `simd128` and `simd256`, each with ten types of elements
    EXPECT_EQ(program.get_types().size(), 35);
}

TEST(program_structure, unknown_paths) {
    shade::program_structure program;
    EXPECT_EQ(program.get_module_definition("a"), nullptr);
    EXPECT_EQ(program.get_type_definition("a"), nullptr);
    EXPECT_EQ(program.get_function_definition("a"), nullptr);
    EXPECT_EQ(program.find_type_definition("i32", "a"), nullptr);
    EXPECT_EQ(program.find_function_definition("f", "a"), nullptr);
    EXPECT_FALSE(program.contains_module_definition("a"));
    EXPECT_FALSE(program.contains_type_definition(""));
    EXPECT_FALSE(program.contains_function_definition(""));
}

TEST(program_structure, definitions_can_only_be_added_once) {
    shade::program_structure program;
    program.add_module_definition("m");
    program.add_type_definition(type_definition::create("m::a"));

    EXPECT_THROW(program.add_module_definition("m"), shade::compiler_exception);
    EXPECT_THROW(program.add_type_definition(type_definition::create("m::a")), shade::compiler_exception);

    //a path with `::` in front of it means the same
    EXPECT_THROW(program.add_module_definition("::m"), shade::compiler_exception);
    EXPECT_THROW(program.add_type_definition(type_definition::create("::m::a")), shade::compiler_exception);
    EXPECT_EQ(program.get_modules().size(), 1);
}

//the path of the global module is empty, and it always exists
TEST(program_structure, global_module) {
    shade::program_structure program;
    EXPECT_EQ(program.get_module_definition(""), program.get_global_module());
    EXPECT_TRUE(program.contains_module_definition(""));
    EXPECT_THROW(program.add_module_definition(""), shade::compiler_exception);
}

TEST(program_structure, paths_that_start_at_the_global_module) {
    shade::program_structure program;
    const auto *module = program.add_module_definition("::m");
    ASSERT_NE(module, nullptr);
    EXPECT_EQ(module->name, "m");
    EXPECT_EQ(module->full_path, "m");
    EXPECT_EQ(program.get_module_definition("m"), module);

    const auto *type = program.add_type_definition(type_definition::create("::m::a"));
    ASSERT_NE(type, nullptr);
    EXPECT_EQ(type->full_path, "m::a");
    EXPECT_EQ(program.get_type_definition("m::a"), type);
}

TEST(program_structure, parent_must_exist) {
    shade::program_structure program;
    EXPECT_EQ(program.add_module_definition("missing::m"), nullptr);
    EXPECT_EQ(program.add_type_definition(type_definition::create("missing::a")), nullptr);
    EXPECT_EQ(program.add_function_to_module("missing", function_definition::create("missing::f", false)), nullptr);
    auto missing_type = type_definition::create("missing");
    type_definition type_without_path;
    EXPECT_EQ(program.add_function_to_type(missing_type, function_definition::create("missing::f", true)), nullptr);
    EXPECT_EQ(program.add_function_to_type(type_without_path, function_definition::create("f", true)), nullptr);

    //nothing has been registered
    EXPECT_FALSE(program.contains_module_definition("missing::m"));
    EXPECT_FALSE(program.contains_type_definition("missing::a"));
    EXPECT_TRUE(program.get_modules().empty());
    EXPECT_TRUE(program.get_functions().empty());
    //also `simd128` and `simd256`, each with ten types of elements
    EXPECT_EQ(program.get_types().size(), 35);
}

TEST(program_structure, type_needs_a_path) {
    shade::program_structure program;
    type_definition type;
    type.name = "a";
    EXPECT_THROW(program.add_type_definition(type), shade::compiler_exception);
    EXPECT_FALSE(program.contains_type_definition(""));
}

//the given module decides, and not the path that the function was created with
TEST(program_structure, function_is_added_to_the_given_module) {
    shade::program_structure program;
    const auto *module = program.add_module_definition("m");
    const auto *function = program.add_function_to_module("m", function_definition::create("missing::f", false));

    ASSERT_NE(function, nullptr);
    EXPECT_EQ(function->full_path, "m::f");
    EXPECT_EQ(function->parent_path, "m");
    EXPECT_EQ(function->related_module, module);
    EXPECT_EQ(program.get_function_definition("m::f"), function);
}

//see /docs/compiler/parser/definitions.md#functions-with-the-same-name
TEST(program_structure, functions_with_the_same_path) {
    shade::program_structure program;
    program.add_module_definition("m");
    auto *first = program.add_function_to_module("m", function_definition::create("m::f", false));
    auto *second = program.add_function_to_module("m", function_definition::create("m::f", false));
    program.add_function_to_module("m", function_definition::create("m::g", false));

    const auto functions = program.get_function_definitions("m::f");
    ASSERT_EQ(functions.size(), 2);
    EXPECT_EQ(functions[0], first);
    EXPECT_EQ(functions[1], second);
    EXPECT_EQ(program.get_function_definition("m::f"), first);
    EXPECT_EQ(program.get_module_definition("m")->find_functions_by_relative_path("f"), (std::vector{first, second}));
    EXPECT_TRUE(program.get_function_definitions("m::h").empty());
    EXPECT_TRUE(program.get_module_definition("m")->find_functions_by_relative_path("h").empty());
}

//see /docs/compiler/parser/definitions.md#structs-with-the-same-name
TEST(program_structure, types_with_the_same_path) {
    shade::program_structure program;
    program.add_module_definition("m");
    program.add_module_definition("m::n");
    const auto add_type = [&program](const std::string_view path, const size_t generic_parameter_count) {
        auto type = type_definition::create(path);
        type.generic_parameter_count = generic_parameter_count;
        return program.add_type_definition(type);
    };

    auto *const plain = add_type("m::a", 0);
    auto *const with_two = add_type("m::a", 2);
    auto *const global = add_type("a", 1);
    auto *const nearest = add_type("m::n::a", 3);

    EXPECT_THROW(add_type("m::a", 0), shade::compiler_exception);
    EXPECT_THROW(add_type("m::a", 2), shade::compiler_exception);

    EXPECT_TRUE(program.contains_type_definition("m::a"));
    EXPECT_EQ(program.get_type_definition("m::a"), plain);
    EXPECT_EQ(program.get_type_definition("m::a", 2), with_two);
    EXPECT_EQ(program.get_type_definition("m::a", 1), nullptr);
    EXPECT_TRUE(std::ranges::equal(program.get_type_definitions("m::a"), std::vector{plain, with_two}));
    EXPECT_TRUE(program.get_type_definitions("m::b").empty());

    //a type with another number of parameters is skipped
    EXPECT_EQ(program.find_type_definition("a", "m::n"), plain);
    EXPECT_EQ(program.find_type_definition("a", "m::n", 1), global);
    EXPECT_EQ(program.find_type_definition("a", "m::n", 2), with_two);
    EXPECT_EQ(program.find_type_definition("a", "m::n", 3), nearest);
    EXPECT_EQ(program.find_type_definition("a", "m::n", 4), nullptr);
    EXPECT_EQ(program.find_type_definition("a", "missing"), nullptr);

    //only the nearest module that has the name counts
    EXPECT_EQ(program.find_type_definitions("a", "m::n"), std::vector{nearest});
    EXPECT_EQ(program.find_type_definitions("a", "m"), (std::vector{plain, with_two}));
    EXPECT_EQ(program.find_type_definitions("::a", "m"), std::vector{global});
    EXPECT_TRUE(program.find_type_definitions("b", "m").empty());
    EXPECT_TRUE(program.find_type_definitions("a", "missing").empty());

    //their methods have the same path, but each belongs to its own type
    const auto *const plain_method = program.add_function_to_type(*plain, function_definition::create("m::a::f", true));
    const auto *const generic_method = program.add_function_to_type(*with_two, function_definition::create("m::a::f", true));
    EXPECT_EQ(plain_method->related_type, plain);
    EXPECT_EQ(generic_method->related_type, with_two);
    EXPECT_EQ(plain->methods.size(), 1);
    EXPECT_EQ(with_two->methods.size(), 1);
    EXPECT_EQ(program.get_function_definitions("m::a::f").size(), 2);
}

TEST(program_structure, methods_of_an_added_type_are_registered) {
    shade::program_structure program;
    auto type = type_definition::create("a");
    type.add_method(function_definition::create("a::f", true));

    auto *added_type = program.add_type_definition(type);
    ASSERT_NE(added_type, nullptr);
    EXPECT_EQ(program.get_function_definition("a::f"), added_type->find_method("f"));
    EXPECT_NE(program.get_function_definition("a::f"), nullptr);
}

TEST(program_structure, pointers_stay_valid_while_definitions_are_added) {
    shade::program_structure program;
    const auto *module = program.add_module_definition("m");
    auto *type = program.add_type_definition(type_definition::create("m::a"));
    const auto *function = program.add_function_to_module("m", function_definition::create("m::f", false));
    const auto *method = program.add_function_to_type(*type, function_definition::create("m::a::g", true));

    for (size_t index = 0; index < 1000; ++index) {
        const auto name = shade::cstring("m::x") + shade::cstring::from_u64(index);
        program.add_module_definition(name);
        program.add_type_definition(type_definition::create(name));
        program.add_function_to_module("m", function_definition::create(name, false));
        program.add_function_to_type(*type, function_definition::create(name, true));
    }

    EXPECT_EQ(program.get_module_definition("m"), module);
    EXPECT_EQ(program.get_type_definition("m::a"), type);
    EXPECT_EQ(program.get_function_definition("m::f"), function);
    EXPECT_EQ(program.get_function_definition("m::a::g"), method);
    EXPECT_EQ(method->related_type, type);
    EXPECT_EQ(method->related_module, module);
    EXPECT_EQ(type->related_module, module);
}

//modules, types and functions refer to each other, so a copy or a moved instance would refer to the old one
TEST(program_structure, cannot_be_copied_or_moved) {
    EXPECT_FALSE(std::is_copy_constructible_v<shade::program_structure>);
    EXPECT_FALSE(std::is_move_constructible_v<shade::program_structure>);
    EXPECT_FALSE(std::is_move_assignable_v<shade::program_structure>);
    EXPECT_FALSE(std::is_move_constructible_v<shade::module_definition>);
    EXPECT_FALSE(std::is_move_assignable_v<shade::module_definition>);
}
