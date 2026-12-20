//
// Created by Laurens Ruijtenberg on 11/09/2026.
//

#include <vector>

#include <gtest/gtest.h>

#include <compiler/lang/path_utils.hpp>
#include <shared/utils/cstring.hpp>

TEST(namespaces, global_path) {
    const auto global_path = shade::path_utils::get_global_path();
    ASSERT_EQ(global_path, shade::cstring::empty());
}

TEST(namespaces, part_splitting) {
    const auto parts = shade::path_utils::get_parts_from_path("a::b::c");
    ASSERT_EQ(parts.size(), 3);
    ASSERT_EQ(parts[0], "a");
    ASSERT_EQ(parts[1], "b");
    ASSERT_EQ(parts[2], "c");
}

TEST(namespaces, part_splitting_inc_global) {
    const auto parts = shade::path_utils::get_parts_from_path("::a::b::c");
    ASSERT_EQ(parts.size(), 3);
    ASSERT_EQ(parts[0], "a");
    ASSERT_EQ(parts[1], "b");
    ASSERT_EQ(parts[2], "c");
}

TEST(namespaces, get_type_from_path) {
    const auto type_name = shade::path_utils::get_object_from_path("a::b::c");
    ASSERT_EQ(type_name, "c");
}

TEST(namespaces, split_merged) {
    const auto parts = shade::path_utils::get_parts_from_path("a::b::c");
    const auto merged = shade::path_utils::get_path_from_parts(parts);
    ASSERT_EQ(merged, "a::b::c");
}

TEST(namespaces, get_relative_path) {
    const auto relative_path = shade::path_utils::get_relative_path("a::b::c", "a::b");
    ASSERT_EQ(relative_path, "c");
}

TEST(namespaces, get_relative_path_inc_global) {
    const auto relative_path = shade::path_utils::get_relative_path("a::b::c", "::a::b");
    ASSERT_EQ(relative_path, "c");
}

TEST(namespaces, is_part_of) {
    const auto is_part = shade::path_utils::is_part_of("a::b::c", "a::b");
    ASSERT_TRUE(is_part);
}

//see /docs/compiler/parser/struct-instances.md#finding-or-creating-an-instance
TEST(path_utils, generic_arguments_do_not_divide_a_path) {
    const shade::cstring path = "m::n::pair<ref a::x, b::box<ref func(a::x) -> a::x>>::get";
    EXPECT_EQ(shade::path_utils::get_parts_from_path(path), (std::vector<shade::cstring>{"m", "n", "pair<ref a::x, b::box<ref func(a::x) -> a::x>>", "get"}));
    EXPECT_EQ(shade::path_utils::get_object_from_path(path), "get");
    EXPECT_EQ(shade::path_utils::get_parent_namespace_from_path(path), "m::n::pair<ref a::x, b::box<ref func(a::x) -> a::x>>");
    EXPECT_EQ(shade::path_utils::get_parts_from_path("::a::b"), (std::vector<shade::cstring>{"a", "b"}));
}
