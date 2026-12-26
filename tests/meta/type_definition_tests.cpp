//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/compiler_exception.hpp>
#include <compiler/frontend/meta/function_definition.hpp>
#include <compiler/frontend/meta/function_type.hpp>
#include <compiler/frontend/meta/module_definition.hpp>
#include <compiler/frontend/meta/type_definition.hpp>
#include <compiler/frontend/meta/type_expression.hpp>

using shade::primitive_types;
using shade::type_definition;
using shade::type_expression;

/// The primitive types that are used as the type of a field.
struct type_definition_layout : testing::Test {
    type_definition u8_type = type_definition::get_for_primitive_type(primitive_types::u8);
    type_definition i32_type = type_definition::get_for_primitive_type(primitive_types::i32);
    type_definition i64_type = type_definition::get_for_primitive_type(primitive_types::i64);
    type_definition string_type = type_definition::get_for_primitive_type(primitive_types::string);

    static std::vector<size_t> get_offsets(const type_definition &type) {
        std::vector<size_t> offsets;

        for (const auto &field : type.fields) {
            offsets.push_back(field.offset);
        }

        return offsets;
    }
};

/// The generic type `box<T>` with a field of the type `T`, between two fields of the type `u8`.
struct type_definition_generics : type_definition_layout {
    type_definition parameter_type = type_definition::create("T");
    type_definition box_type = type_definition::create("m::box");

    type_definition_generics() {
        parameter_type.is_struct = false;
        parameter_type.is_generic_type = true;
        box_type.is_generic_type = true;
        box_type.generics = {"T"};
        box_type.add_field("first", {.type = &u8_type});
        box_type.add_field("value", {.type = &parameter_type});
        box_type.add_field("last", {.type = &u8_type});
    }
};

TEST(type_definition, primitive_sizes) {
    const std::vector<std::pair<primitive_types, size_t>> expected_sizes = {
        {primitive_types::boolean, 1}, {primitive_types::u8, 1}, {primitive_types::i8, 1},
        {primitive_types::u16, 2}, {primitive_types::i16, 2},
        {primitive_types::u32, 4}, {primitive_types::i32, 4}, {primitive_types::f32, 4}, {primitive_types::character, 4},
        {primitive_types::u64, 8}, {primitive_types::i64, 8}, {primitive_types::f64, 8},
        {primitive_types::string, 16}
    };

    for (const auto &[primitive_type, expected_size] : expected_sizes) {
        const auto type = type_definition::get_for_primitive_type(primitive_type);
        EXPECT_EQ(type.get_size(), expected_size) << type.name.to_c_string();
    }
}

TEST(type_definition, primitive_type_must_exist) {
    EXPECT_THROW(type_definition::get_for_primitive_type(primitive_types::nothing), shade::compiler_exception);
    EXPECT_THROW(type_definition::get_for_primitive_type(primitive_types::unknown), shade::compiler_exception);
}

TEST(type_definition, enum_is_stored_as_i32) {
    auto color = type_definition::create("color");
    color.is_struct = false;
    color.is_enum = true;
    EXPECT_EQ(color.get_size(), 4);
}

//see /docs/compiler/parser/enums.md#integer-type
TEST(type_definition, enum_takes_the_size_of_its_integer_type) {
    auto color = type_definition::create("color");
    color.is_struct = false;
    color.is_enum = true;

    for (const auto &[integer_type, size] : std::vector<std::pair<primitive_types, size_t>>{{primitive_types::u8, 1}, {primitive_types::i16, 2}, {primitive_types::u32, 4}, {primitive_types::i64, 8}}) {
        color.enum_type = integer_type;
        EXPECT_EQ(color.get_size(), size);
        EXPECT_EQ(color.get_alignment(), size);
    }
}

TEST(type_definition, hash_needs_a_path) {
    EXPECT_THROW(static_cast<void>(type_definition{}.get_hash()), shade::compiler_exception);
    EXPECT_EQ(type_definition::create("m::a").get_hash(), type_definition::create("m::a").get_hash());
    EXPECT_NE(type_definition::create("m::a").get_hash(), type_definition::create("n::a").get_hash());
}

TEST_F(type_definition_layout, empty_struct) {
    auto type = type_definition::create("empty");
    EXPECT_EQ(type.get_size(), 0);
    EXPECT_NO_THROW(type.calculate_offsets());
}

TEST_F(type_definition_layout, fields_keep_their_own_name) {
    auto type = type_definition::create("point");
    type.add_field("x", {.type = &i32_type});
    type.add_field("y", {.type = &u8_type});

    ASSERT_NE(type.find_field("x"), nullptr);
    ASSERT_NE(type.find_field("y"), nullptr);
    EXPECT_EQ(type.find_field("y")->type_declaration.type, &u8_type);
    EXPECT_EQ(type.find_field("point"), nullptr);
}

//the example in /docs/language/types/layout.md#layout
TEST_F(type_definition_layout, struct_has_the_layout_of_c) {
    auto type = type_definition::create("sample");
    type.add_field("a", {.type = &u8_type});
    type.add_field("b", {.type = &i32_type});
    type.add_field("c", {.type = &u8_type});

    EXPECT_EQ(get_offsets(type), (std::vector<size_t>{0, 4, 8}));
    EXPECT_EQ(type.get_size(), 12);
}

TEST_F(type_definition_layout, recalculating_gives_the_same_offsets) {
    auto type = type_definition::create("sample");
    type.add_field("a", {.type = &u8_type});
    type.add_field("b", {.type = &i64_type});
    type.add_field("c", {.type = &u8_type});
    type.add_field("d", {.type = &string_type});
    type.add_field("e", {.type = &i32_type});

    const std::vector<size_t> expected_offsets = {0, 8, 16, 24, 40};
    EXPECT_EQ(get_offsets(type), expected_offsets);
    type.calculate_offsets();
    EXPECT_EQ(get_offsets(type), expected_offsets);
    EXPECT_EQ(type.get_size(), 48);
}

TEST_F(type_definition_layout, references_pointers_and_arrays) {
    auto type = type_definition::create("sample");
    type.add_field("reference", {.type = &u8_type, .is_ref = true});
    type.add_field("pointer", {.type = &u8_type, .pointer_count = 1});
    type.add_field("dynamic_array", {.type = &u8_type, .array_parts = {{.is_dynamic = true}}});
    type.add_field("fixed_array", {.type = &u8_type, .array_parts = {{.size = 5}}});
    type.add_field("number", {.type = &i32_type});

    EXPECT_EQ(get_offsets(type), (std::vector<size_t>{0, 16, 24, 40, 48}));
    EXPECT_EQ(type.get_size(), 56);
}

//a modifier applies to the array as a whole, see /docs/language/types/type-expressions.md#modifiers
TEST_F(type_definition_layout, reference_to_an_array_is_one_reference) {
    const type_expression reference{.type = &i32_type, .array_parts = {{.size = 5}}, .is_ref = true};
    const type_expression owned_reference{.type = &i32_type, .array_parts = {{.size = 5}}, .is_owned = true, .is_ref = true};
    const type_expression pointer{.type = &i32_type, .array_parts = {{.size = 5}}, .pointer_count = 1};
    const type_expression dynamic_array_reference{.type = &i32_type, .array_parts = {{.is_dynamic = true}}, .is_ref = true};

    EXPECT_EQ(reference.get_size(), 16);
    EXPECT_EQ(owned_reference.get_size(), 16);
    EXPECT_EQ(pointer.get_size(), 8);
    EXPECT_EQ(dynamic_array_reference.get_size(), 16);
    EXPECT_EQ(reference.get_alignment(), 8);
}

//the last brackets are the innermost array, see /docs/language/types/arrays.md#arrays
TEST_F(type_definition_layout, several_array_parts) {
    const type_expression grid{.type = &i32_type, .array_parts = {{.size = 3}, {.size = 4}}};
    const type_expression rows{.type = &i32_type, .array_parts = {{.size = 3}, {.is_dynamic = true}}};
    const type_expression lines{.type = &i32_type, .array_parts = {{.is_dynamic = true}, {.size = 4}}};

    EXPECT_EQ(grid.get_size(), 48);
    EXPECT_EQ(grid.get_alignment(), 4);
    EXPECT_FALSE(grid.is_stored_by_address());
    EXPECT_EQ(rows.get_size(), 48);
    EXPECT_EQ(rows.get_alignment(), 8);
    EXPECT_EQ(lines.get_size(), 16);
    EXPECT_EQ(lines.get_alignment(), 8);
}

TEST_F(type_definition_layout, array_that_is_too_large) {
    const type_expression array{.type = &i64_type, .array_parts = {{.size = 0x2000000000000000}}};
    EXPECT_FALSE(array.has_valid_array_size());
    EXPECT_EQ(array.get_size(), shade::largest_size);

    //sizes and offsets stop at the limit, so they never become small again
    auto type = type_definition::create("sample");

    for (const std::string_view name : {"a", "b", "c"}) {
        type.add_field(name, {.type = &u8_type, .array_parts = {{.size = 0x6000000000000000}}});
    }

    EXPECT_EQ(type.get_size(), shade::largest_size);
    EXPECT_EQ(get_offsets(type), (std::vector<size_t>{0, 0x6000000000000000, shade::largest_size}));

    const type_expression pointer{.type = &i64_type, .array_parts = {{.size = 0x2000000000000000}}, .pointer_count = 1};
    EXPECT_EQ(pointer.get_size(), 8);
}

TEST_F(type_definition_layout, nested_struct_keeps_its_own_alignment) {
    auto inner = type_definition::create("inner");
    inner.add_field("a", {.type = &i32_type});
    inner.add_field("b", {.type = &i32_type});
    inner.add_field("c", {.type = &i32_type});

    auto outer = type_definition::create("outer");
    outer.add_field("a", {.type = &u8_type});
    outer.add_field("inner", {.type = &inner});
    outer.add_field("b", {.type = &u8_type});

    EXPECT_EQ(get_offsets(outer), (std::vector<size_t>{0, 4, 16}));
    EXPECT_EQ(outer.get_size(), 20);
}

TEST_F(type_definition_layout, field_of_an_empty_struct_takes_no_space) {
    auto empty = type_definition::create("empty");
    auto type = type_definition::create("sample");
    type.add_field("a", {.type = &u8_type});
    type.add_field("nothing", {.type = &empty});
    type.add_field("b", {.type = &u8_type});
    type.calculate_offsets();

    EXPECT_EQ(get_offsets(type), (std::vector<size_t>{0, 1, 1}));
    EXPECT_EQ(type.get_size(), 2);
}

TEST_F(type_definition_layout, field_without_a_type) {
    auto type = type_definition::create("sample");
    EXPECT_THROW(type.add_field("a", {}), shade::compiler_exception);
    EXPECT_TRUE(type.fields.empty());

    type.fields.push_back({.name = "a"});
    EXPECT_FALSE(type.are_fields_valid());
    EXPECT_THROW(static_cast<void>(type.get_size()), shade::compiler_exception);
    EXPECT_THROW(type.calculate_offsets(), shade::compiler_exception);
}

TEST_F(type_definition_layout, struct_can_refer_to_itself) {
    auto node = type_definition::create("node");
    node.add_field("value", {.type = &i32_type});
    node.add_field("next", {.type = &node, .is_owned = true, .is_ref = true});
    node.add_field("children", {.type = &node, .array_parts = {{.is_dynamic = true}}});

    EXPECT_EQ(get_offsets(node), (std::vector<size_t>{0, 8, 24}));
    EXPECT_EQ(node.get_size(), 40);
}

//the size of such a struct is infinite: calculating it would never end
TEST_F(type_definition_layout, struct_cannot_contain_itself) {
    auto first = type_definition::create("first");
    auto second = type_definition::create("second");
    EXPECT_THROW(first.add_field("self", {.type = &first}), shade::compiler_exception);
    EXPECT_THROW(first.add_field("selves", {.type = &first, .array_parts = {{.size = 2}}}), shade::compiler_exception);

    first.add_field("other", {.type = &second});
    EXPECT_THROW(second.add_field("other", {.type = &first}), shade::compiler_exception);
    EXPECT_EQ(first.get_size(), 0);
}

TEST(type_definition, added_method_belongs_to_the_type) {
    auto type = type_definition::create("m::a");
    const auto *method = type.add_method(shade::function_definition::create("somewhere::f", false));

    ASSERT_NE(method, nullptr);
    EXPECT_EQ(method, type.find_method("f"));
    EXPECT_EQ(method->full_path, "m::a::f");
    EXPECT_EQ(method->parent_path, "m::a");
    EXPECT_EQ(method->related_type, &type);
    EXPECT_TRUE(method->is_method);
    EXPECT_EQ(type.find_method("g"), nullptr);
}

TEST_F(type_definition_generics, monomorphize_fills_in_the_argument) {
    auto result = box_type.monomorphize({{.type = &i64_type}});

    ASSERT_TRUE(result.has_value());
    ASSERT_NE(result->find_field("value"), nullptr);
    EXPECT_EQ(result->find_field("value")->type_declaration.type, &i64_type);
    EXPECT_EQ(get_offsets(*result), (std::vector<size_t>{0, 8, 16}));
    EXPECT_EQ(result->get_size(), 24);

    //all arguments are filled in, so there is nothing left to monomorphize
    EXPECT_FALSE(result->is_generic_type);
    EXPECT_EQ(result->monomorphize({{.type = &i64_type}}).error(), shade::generics_error::not_a_generic_type);
}

TEST_F(type_definition_generics, monomorphize_does_not_change_the_generic_type) {
    ASSERT_TRUE(box_type.monomorphize({{.type = &i64_type}}).has_value());

    EXPECT_EQ(box_type.name, "box");
    EXPECT_EQ(box_type.find_field("value")->type_declaration.type, &parameter_type);

    //so it can be used again, with another type
    auto second_result = box_type.monomorphize({{.type = &i32_type}});
    ASSERT_TRUE(second_result.has_value());
    EXPECT_EQ(second_result->find_field("value")->type_declaration.type, &i32_type);
    EXPECT_EQ(get_offsets(*second_result), (std::vector<size_t>{0, 4, 8}));
}

TEST_F(type_definition_generics, monomorphize_keeps_the_modifiers_of_a_field) {
    box_type.add_field("reference", {.type = &parameter_type, .is_ref = true});
    auto result = box_type.monomorphize({{.type = &u8_type}});

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->find_field("reference")->type_declaration.type, &u8_type);
    EXPECT_TRUE(result->find_field("reference")->type_declaration.is_ref);
    EXPECT_EQ(get_offsets(*result), (std::vector<size_t>{0, 1, 2, 8}));
}

//two generic types are only the same if all their arguments are the same, also if no field uses the argument
TEST_F(type_definition_generics, each_combination_of_arguments_is_a_different_type) {
    auto tag_type = type_definition::create("m::tag");
    tag_type.generics = {"T", "U"};

    const auto first = tag_type.monomorphize({{.type = &i32_type}, {.type = &u8_type}});
    const auto same = tag_type.monomorphize({{.type = &i32_type}, {.type = &u8_type}});
    const auto swapped = tag_type.monomorphize({{.type = &u8_type}, {.type = &i32_type}});
    ASSERT_TRUE(first.has_value() && same.has_value() && swapped.has_value());

    EXPECT_EQ(first->full_path, same->full_path);
    EXPECT_NE(first->full_path, swapped->full_path);
    EXPECT_NE(first->full_path, tag_type.full_path);
    EXPECT_NE(first->get_hash(), swapped->get_hash());
    EXPECT_EQ(first->module_path, "m");
}

TEST_F(type_definition_generics, monomorphize_fills_in_nested_arguments) {
    box_type.add_field("next", {.type = &box_type, .generic_arguments = {{.type = &parameter_type}}, .is_ref = true});
    box_type.add_field("change", {.function = std::make_shared<const shade::function_type>(std::vector<type_expression>{{.type = &parameter_type}}, type_expression{.type = &parameter_type}), .is_ref = true});
    auto result = box_type.monomorphize({{.type = &u8_type}});

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->find_field("next")->type_declaration.generic_arguments.at(0).type, &u8_type);
    EXPECT_EQ(result->find_field("change")->type_declaration.function->parameter_types.at(0).type, &u8_type);
    EXPECT_EQ(result->find_field("change")->type_declaration.function->return_type.type, &u8_type);

    //the function type is shared between copies, so the generic type must still have its own
    EXPECT_EQ(box_type.find_field("change")->type_declaration.function->return_type.type, &parameter_type);
}

TEST_F(type_definition_generics, monomorphize_errors) {
    EXPECT_EQ(i32_type.monomorphize({{.type = &i32_type}}).error(), shade::generics_error::not_a_generic_type);
    EXPECT_EQ(box_type.monomorphize({}).error(), shade::generics_error::generic_count_mismatch);
    EXPECT_EQ(box_type.monomorphize({{.type = &i32_type}, {.type = &i32_type}}).error(), shade::generics_error::generic_count_mismatch);
    EXPECT_EQ(box_type.monomorphize({{.type = nullptr}}).error(), shade::generics_error::target_type_does_not_exist);

    box_type.fields.push_back({.name = "unfinished"});
    EXPECT_EQ(box_type.monomorphize({{.type = &i32_type}}).error(), shade::generics_error::incomplete_type);
}

TEST_F(type_definition_generics, methods_belong_to_the_monomorphized_type_once_it_is_added) {
    box_type.add_method(shade::function_definition::create("m::box::get", true));
    const auto result = box_type.monomorphize({{.type = &i32_type}});
    ASSERT_TRUE(result.has_value());

    shade::module_definition global_module;
    const auto *module = global_module.add_child_module("m");
    auto *added_type = global_module.add_child_type(*result);
    ASSERT_NE(added_type, nullptr);

    const auto *method = added_type->find_method("get");
    ASSERT_NE(method, nullptr);
    EXPECT_EQ(method->related_type, added_type);
    EXPECT_EQ(method->related_module, module);
    EXPECT_EQ(method->parent_path, added_type->full_path);
    EXPECT_EQ(method->full_path, added_type->full_path + "::get");
    EXPECT_EQ(box_type.find_method("get")->full_path, "m::box::get");
}

TEST_F(type_definition_layout, contents_of_a_struct_with_a_known_layout) {
    auto enum_type = type_definition::create("e");
    enum_type.is_struct = false;
    enum_type.is_enum = true;

    auto struct_type = type_definition::create("s");
    struct_type.add_field("value", {.type = &enum_type});
    struct_type.add_field("count", {.type = &i32_type});
    struct_type.are_fields_known = true;
    struct_type.set_layout_known();

    EXPECT_TRUE(struct_type.contains_by_value(enum_type));
    EXPECT_TRUE(struct_type.contains_by_value(i32_type));
    EXPECT_FALSE(struct_type.contains_by_value(i64_type));
}
