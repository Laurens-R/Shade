//
// Created by Laurens Ruijtenberg on 21/12/2026.
//

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/compiler_exception.hpp>
#include <compiler/frontend/meta/definition_builder.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/generated_origin.hpp>
#include <compiler/frontend/meta/generic_scope.hpp>
#include <compiler/frontend/meta/layout_state.hpp>
#include <compiler/frontend/meta/module_definition.hpp>
#include <compiler/frontend/meta/program_structure.hpp>
#include <compiler/frontend/meta/type_checker.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <compiler/frontend/meta/type_expression.hpp>

using shade::definition_builder;
using shade::function_definition;
using shade::generated_kind;
using shade::generated_origin;
using shade::generic_scope;
using shade::type_checker;
using shade::type_definition;
using shade::type_expression;

//see /docs/compiler/generated-definitions.md
struct definition_builder_tests : testing::Test {
    shade::program_structure program;
    definition_builder builder{program};
    shade::module_definition *module = program.add_module_definition("m");
    function_definition *function = program.add_function_to_module("m", function_definition::create("m::f", false));

    type_expression u8_value = {.type = program.get_type_definition("u8")};
    type_expression i32_value = {.type = program.get_type_definition("i32")};
    type_expression i64_value = {.type = program.get_type_definition("i64")};

    generated_origin create_origin(const uint32_t line, const function_definition *surrounding_function) const {
        return {.kind = generated_kind::lambda, .position = {.line = line, .column = 5}, .surrounding_function = surrounding_function};
    }
};

TEST_F(definition_builder_tests, struct_is_registered) {
    const auto &type = builder.create_struct(create_origin(12, function), *module);

    EXPECT_EQ(std::string(type.full_path.to_c_string()), "m::<lambda 12:5 of m::f>");
    EXPECT_EQ(program.get_type_definition("m::<lambda 12:5 of m::f>"), &type);
    EXPECT_TRUE(type.is_struct);
    EXPECT_EQ(type.related_module, module);
    EXPECT_EQ(type.related_token_capture, nullptr);
    ASSERT_TRUE(type.generated_from.has_value());
    EXPECT_EQ(type.generated_from->surrounding_function, function);
    EXPECT_EQ(type.generated_from->position.line, 12);
}

TEST_F(definition_builder_tests, names) {
    //a module-level statement has no surrounding function
    EXPECT_EQ(std::string(builder.create_struct(create_origin(1, nullptr), *program.get_global_module()).full_path.to_c_string()), "<lambda 1:5>");
    EXPECT_EQ(std::string(builder.create_struct(create_origin(1, nullptr), *module).full_path.to_c_string()), "m::<lambda 1:5>");

    //every instance parses the same position again, so the path of the instance is part of the name
    auto generic_function = function_definition::create("m::max", false);
    generic_function.generic_parameters = {std::make_shared<type_definition>(type_definition::create_generic_parameter("T"))};
    const auto *const for_u8 = program.add_function_to_module("m", generic_function.monomorphize({u8_value}));
    const auto *const for_i32 = program.add_function_to_module("m", generic_function.monomorphize({i32_value}));
    const auto &type = builder.create_struct(create_origin(1, for_u8), *module);

    EXPECT_EQ(std::string(type.full_path.to_c_string()), "m::<lambda 1:5 of m::max<u8>>");
    EXPECT_EQ(type.related_module, module);
    EXPECT_EQ(std::string(builder.create_struct(create_origin(1, for_i32), *module).full_path.to_c_string()), "m::<lambda 1:5 of m::max<i32>>");
}

TEST_F(definition_builder_tests, function_around_an_external_one) {
    const generated_origin origin{.kind = generated_kind::external_function_value, .position = {.line = 3, .column = 10}, .external_function = function};
    const auto &around = builder.create_function(origin, *module, {}, {});

    EXPECT_EQ(std::string(around.full_path.to_c_string()), "m::<value of m::f>");
    EXPECT_TRUE(around.is_external_function_value());
    EXPECT_FALSE(around.is_generic());
    EXPECT_EQ(program.get_function_definition("m::<value of m::f>"), &around);

    //there is only one for each function
    EXPECT_THROW(builder.create_function(origin, *module, {}, {}), shade::compiler_exception);
    EXPECT_THROW(builder.create_function({.kind = generated_kind::external_function_value}, *module, {}, {}), shade::compiler_exception);
}

TEST_F(definition_builder_tests, names_in_the_source_do_not_find_it) {
    builder.create_struct(create_origin(1, function), *module);
    builder.create_function(create_origin(2, function), *module, {}, {});

    for (const auto *const name : {"lambda", "m::lambda", "f", "m::f"}) {
        EXPECT_EQ(program.find_type_definition(name, "m"), nullptr) << name;
    }

    EXPECT_EQ(program.find_function_definition("lambda", "m"), nullptr);
    EXPECT_EQ(program.find_function_definition("f", "m"), function);
}

TEST_F(definition_builder_tests, layout_is_the_same_as_for_other_structs) {
    auto expected_type = type_definition::create("m::expected");
    auto &type = builder.create_struct(create_origin(1, function), *module);

    for (const auto &[name, field_type] : std::vector<std::pair<const char *, type_expression>>{{"a", {.pointer_count = 1}}, {"b", u8_value}, {"c", i64_value}, {"d", {.type = i32_value.type, .is_ref = true}}, {"e", u8_value}}) {
        expected_type.add_field(name, field_type);
        definition_builder::add_field(type, name, field_type);
    }

    definition_builder::complete(type);

    ASSERT_EQ(type.fields.size(), 5);
    EXPECT_EQ(type.layout, shade::layout_state::known);
    EXPECT_TRUE(type.are_fields_known);
    EXPECT_EQ(type.fields[0].offset, 0);
    EXPECT_EQ(type.fields[2].offset, 16);
    EXPECT_EQ(type.get_size(), 48);
    EXPECT_EQ(type.get_size(), expected_type.get_size());
    EXPECT_TRUE(std::ranges::equal(type.fields, expected_type.fields, {}, &shade::variable_definition::offset, &shade::variable_definition::offset));
}

//an AST node keeps a pointer to the type of a field, while the body can still need other fields
TEST_F(definition_builder_tests, types_of_fields_stay_at_the_same_address) {
    auto &type = builder.create_struct(create_origin(1, function), *module);
    const auto *const first_type = &definition_builder::add_field(type, "first", i32_value).type_declaration;

    for (size_t index = 0; index < 100; ++index) {
        definition_builder::add_field(type, ("field" + std::to_string(index)).c_str(), i64_value);
    }

    definition_builder::complete(type);
    EXPECT_EQ(&type.find_field("first")->type_declaration, first_type);
}

TEST_F(definition_builder_tests, methods) {
    auto &type = builder.create_struct(create_origin(1, function), *module);
    const auto &method = builder.add_method(type, "call", {{.name = "x", .type = u8_value}}, i32_value);

    EXPECT_EQ(std::string(method.full_path.to_c_string()), "m::<lambda 1:5 of m::f>::call");
    EXPECT_EQ(program.get_function_definition(method.full_path), &method);
    EXPECT_EQ(type.find_method("call"), &method);
    EXPECT_EQ(method.related_module, module);
    EXPECT_EQ(method.related_type, &type);
    EXPECT_TRUE(method.is_method);
    EXPECT_TRUE(method.has_return_type);
    EXPECT_EQ(method.this_type.type, &type);
    EXPECT_TRUE(method.this_type.is_ref);
    EXPECT_EQ(std::string(method.get_type().get_name().to_c_string()), "ref func(u8) -> i32");
    EXPECT_FALSE(method.generated_from.has_value());
    EXPECT_EQ(method.get_surrounding_function(), function);

    EXPECT_FALSE(builder.add_method(type, "release", {}, {}).has_return_type);
}

TEST_F(definition_builder_tests, functions) {
    const auto &generated_function = builder.create_function(create_origin(1, function), *module, {{.name = "x", .type = u8_value}}, i32_value);

    EXPECT_EQ(program.get_function_definition("m::<lambda 1:5 of m::f>"), &generated_function);
    EXPECT_EQ(generated_function.related_module, module);
    EXPECT_FALSE(generated_function.is_method);
    EXPECT_TRUE(generated_function.this_type.is_void());
    EXPECT_EQ(generated_function.get_surrounding_function(), function);
    EXPECT_EQ(std::string(generated_function.get_type().get_name().to_c_string()), "ref func(u8) -> i32");
    EXPECT_EQ(function->get_surrounding_function(), nullptr);
}

TEST_F(definition_builder_tests, mistakes_in_the_compiler) {
    auto &type = builder.create_struct(create_origin(1, function), *module);
    definition_builder::add_field(type, "a", i32_value);
    builder.create_function(create_origin(2, function), *module, {}, {});

    EXPECT_THROW(builder.create_struct(create_origin(1, function), *module), shade::compiler_exception);
    EXPECT_THROW(builder.create_function(create_origin(2, function), *module, {}, {}), shade::compiler_exception);
    EXPECT_THROW(definition_builder::add_field(type, "a", i32_value), shade::compiler_exception);

    definition_builder::complete(type);
    EXPECT_THROW(definition_builder::add_field(type, "b", i32_value), shade::compiler_exception);
    EXPECT_THROW(definition_builder::complete(type), shade::compiler_exception);

    //a definition in the source is never changed
    auto source_type = type_definition::create("m::s");
    EXPECT_THROW(definition_builder::add_field(source_type, "a", i32_value), shade::compiler_exception);
    EXPECT_THROW(builder.add_method(source_type, "call", {}, {}), shade::compiler_exception);
    EXPECT_THROW(definition_builder::complete(source_type), shade::compiler_exception);
}

TEST_F(definition_builder_tests, access_to_private_members) {
    auto &owner = *program.add_type_definition(type_definition::create("m::s"));
    const auto *const method = owner.add_method(function_definition::create("m::s::g", true));

    auto &outer_type = builder.create_struct(create_origin(1, method), *module);
    const auto &outer_method = builder.add_method(outer_type, "call", {}, {});
    auto &inner_type = builder.create_struct(create_origin(2, &outer_method), *module);
    const auto &inner_method = builder.add_method(inner_type, "call", {}, {});

    EXPECT_TRUE(type_checker::can_access_private(owner, &outer_method));
    EXPECT_TRUE(type_checker::can_access_private(owner, &inner_method));
    EXPECT_TRUE(type_checker::can_access_private(outer_type, &inner_method));

    auto &other_type = builder.create_struct(create_origin(3, function), *module);
    EXPECT_FALSE(type_checker::can_access_private(owner, &builder.add_method(other_type, "call", {}, {})));
    EXPECT_FALSE(type_checker::can_access_private(inner_type, method));
}

TEST_F(definition_builder_tests, generic_code) {
    const auto parameter = std::make_shared<type_definition>(type_definition::create_generic_parameter("T"));
    auto generic_function = function_definition::create("m::max", false);
    generic_function.generic_parameters = {parameter};
    const auto *const function_template = program.add_function_to_module("m", generic_function);
    const auto *const instance = program.add_function_to_module("m", function_template->monomorphize({u8_value}));

    auto &template_type = builder.create_struct(create_origin(1, function_template), *module);
    const auto &template_method = builder.add_method(template_type, "call", {}, {});
    auto &nested_type = builder.create_struct(create_origin(2, &template_method), *module);
    const auto &nested_method = builder.add_method(nested_type, "call", {}, {});
    auto &instance_type = builder.create_struct(create_origin(1, instance), *module);
    const auto &instance_method = builder.add_method(instance_type, "call", {}, {});

    EXPECT_TRUE(template_type.is_template());
    EXPECT_TRUE(nested_type.is_template());
    EXPECT_TRUE(template_method.is_generic());
    EXPECT_TRUE(nested_method.is_generic());
    EXPECT_FALSE(instance_type.is_template());
    EXPECT_FALSE(instance_method.is_generic());
    EXPECT_FALSE(type_definition::create("m::s").is_template());

    EXPECT_EQ(generic_scope::create(nested_method).find_parameter("T"), parameter.get());
    EXPECT_EQ(generic_scope::create(nested_method).find_argument("T"), nullptr);
    EXPECT_EQ(generic_scope::create(nested_method).find_parameter("U"), nullptr);

    const auto *const argument = generic_scope::create(instance_method).find_argument("T");
    ASSERT_NE(argument, nullptr);
    EXPECT_EQ(argument->type, u8_value.type);

    //the size of a field is not known in a template
    definition_builder::add_field(template_type, "value", {.type = parameter.get()});
    EXPECT_NO_THROW(definition_builder::complete(template_type));
}
