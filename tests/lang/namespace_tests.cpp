//
// Created by Laurens Ruijtenberg on 11/09/2026.
//

#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/lang/path_utils.hpp>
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

//see /docs/compiler/parser/definitions.md#dividing-a-path
TEST(path_utils, last_part_and_the_parts_before_it) {
    struct path_case {
        std::string_view path;
        std::string_view parent_path;
        std::string_view name;
    };

    const std::vector<path_case> cases = {
        {"", "", ""},
        {"::", "", ""},
        {"::::", "", ""},
        {"d", "", "d"},
        {"::d", "", "d"},
        {"a::", "", "a"},
        {"a::b", "a", "b"},
        {"::a::b", "a", "b"},
        {"a::b::", "a", "b"},
        {"a::::b", "a", "b"},
        {"a::::b::c", "a::b", "c"},
        {"::a::b::c", "a::b", "c"},
        {"a:::b", "a", ":b"},
        {"a:::b::c", "a:::b", "c"},
        {"a::b:::c", "a::b", ":c"},
        {"a:::", "a", ":"},
        {"a::>", "a", ">"},
        {"a::>::", "a", ">"},
        {">", "", ">"},
        {"box<a::b>", "", "box<a::b>"},
        {"box<a::b>::get", "box<a::b>", "get"},
        {"m::box<box<a::b>>::get", "m::box<box<a::b>>", "get"},
        {"m::box<ref func(a::x) -> a::x>::get", "m::box<ref func(a::x) -> a::x>", "get"},
        {"m::box<ref func() -> i32>", "m", "box<ref func() -> i32>"},
    };

    for (const auto &[path, parent_path, name] : cases) {
        EXPECT_EQ(shade::path_utils::get_parent_namespace_from_path(path), parent_path) << path;
        EXPECT_EQ(shade::path_utils::get_object_from_path(path), name) << path;

        //the parts together must give the same
        auto parts = shade::path_utils::get_parts_from_path(path);
        EXPECT_EQ(parts.empty() ? shade::cstring::empty() : parts.back(), name) << path;
        EXPECT_EQ(shade::path_utils::split(path).size(), parts.size()) << path;

        if (!parts.empty()) {
            parts.pop_back();
        }

        EXPECT_EQ(shade::path_utils::get_path_from_parts(parts), parent_path) << path;
    }
}
