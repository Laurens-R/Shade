//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include <runtime/array.hpp>
#include <runtime/host/host_type.hpp>
#include <runtime/owned_array.hpp>
#include <runtime/owned_reference.hpp>
#include <runtime/reference.hpp>
#include <runtime/runtime.hpp>
#include <runtime/value.hpp>

#include "loaded_program.hpp"

using shade::array;
using shade::owned_array;
using shade::owned_reference;
using shade::reference;
using shade::runtime;
using shade::value;

//Every combination of two levels. It either has the name of the same type in Shade, or does not exist. See /docs/language/types/type-expressions.md#modifiers and /docs/runtime/host-interface.md#types.

namespace {
    struct point {
        int32_t x;
    };

    enum class color : uint8_t { red };

    /// `list<i32[]>` and others: only generic code can have an array with an owner around one without.
    template <typename type>
    struct list {
        owned_array<type> items;
    };

    struct holder {
        point *a;
        point **b;
        reference<point> c;
        owned_reference<point> d;
        array<reference<point>> e;
        owned_array<reference<point>> f;
        std::array<owned_reference<point>, 2> g;
        std::array<owned_array<point *>, 2> h;
    };

    template <typename... types>
    constexpr bool exists = (shade::host_type<types>::exists || ...);

    template <typename... types>
    constexpr bool can_be_passed = (shade::host_type<types>::can_be_passed || ...);

    template <typename type>
    using fixed = std::array<type, 2>;

    /// The names of types in Shade, and whether a program with a function for each one has it with these types of C++.
    class type_table {
        private:
            struct entry {
                std::string name;
                std::function<bool(const runtime &, std::string_view)> is_found;
            };

            std::vector<entry> p_entries;

        public:
            template <typename type>
            void add(const std::string_view name) {
                //an array with an owner in it can only be passed as a value that is released
                using parameter = std::conditional_t<shade::host_type<type>::can_be_passed, type, value<type>>;
                static_assert(shade::host_type<type>::exists && shade::host_type<parameter>::can_be_passed);
                p_entries.push_back({.name = std::string(name), .is_found = [](const runtime &runtime, const std::string_view path) { return runtime.find_function<void(parameter)>(path).has_value(); }});
            }

            void check() const {
                std::string source = "struct point { i32 x; }\nenum u8 color { red }\n";

                for (size_t index = 0; index < p_entries.size(); ++index) {
                    source += "func f" + std::to_string(index) + "(" + p_entries[index].name + " a) { }\n";
                }

                runtime runtime;
                runtime.add_struct<point>("point").field<&point::x>("x");
                runtime.add_enum<color>("color");
                ASSERT_EQ(load_program(runtime, source), "");

                for (size_t index = 0; index < p_entries.size(); ++index) {
                    for (size_t other = 0; other < p_entries.size(); ++other) {
                        const bool is_same = p_entries[index].name == p_entries[other].name;
                        EXPECT_EQ(p_entries[index].is_found(runtime, "f" + std::to_string(other)), is_same) << p_entries[index].name << " and " << p_entries[other].name;
                    }
                }
            }
    };
}

//`ptr` only refers to a value or another `ptr`
static_assert(!exists<reference<point> *, owned_reference<point> *, array<point> *, owned_array<point> *, fixed<point> *, value<point> *>);
static_assert(!exists<const reference<point> *, const owned_reference<point> *, const array<point> *, const owned_array<point> *, const fixed<point> *>);
static_assert(!exists<reference<const point> **, array<const int32_t> **, fixed<int32_t> **>);
static_assert(!can_be_passed<reference<point> *, owned_reference<point> *, array<point> *, owned_array<point> *, fixed<point> *, value<point> *>);

//there is no `ref ptr`, and every other type is a reference itself or has no reference to it as a whole
static_assert(!exists<reference<point *>, reference<const point *>, reference<point *const>, reference<reference<point>>, reference<owned_reference<point>>, reference<array<point>>, reference<owned_array<point>>, reference<fixed<point>>, reference<value<point>>>);
static_assert(!exists<owned_reference<point *>, owned_reference<const point *>, owned_reference<reference<point>>, owned_reference<owned_reference<point>>, owned_reference<array<point>>, owned_reference<owned_array<point>>, owned_reference<fixed<point>>, owned_reference<value<point>>, owned_reference<const point>>);
static_assert(!can_be_passed<reference<point *>, reference<reference<point>>, reference<array<point>>, owned_reference<point *>, owned_reference<reference<point>>, owned_reference<array<point>>>);

//an array without an owner cannot have elements with one
static_assert(!exists<array<owned_reference<point>>, array<owned_array<point>>, array<fixed<owned_reference<point>>>, array<fixed<owned_array<point>>>, array<const owned_reference<point>>, array<const owned_array<const point>>>);
static_assert(!exists<array<value<point>>, owned_array<value<point>>, fixed<value<point>>>);

//only a struct or fixed array can be a `shade::value`
static_assert(!can_be_passed<value<point *>, value<reference<point>>, value<owned_reference<point>>, value<array<point>>, value<owned_array<point>>, value<value<point>>, value<int32_t>>);
static_assert(can_be_passed<value<point>> && can_be_passed<value<fixed<point>>>);

//a combination that does not exist does not exist inside another one either
static_assert(!exists<array<reference<point *>>, owned_array<reference<point> *>, fixed<owned_reference<reference<point>>>, fixed<array<point> *>, array<array<reference<reference<point>>>>>);

//`const` holds for everything behind it in Shade, so the host cannot have a constant level with something behind it that it can change
static_assert(!exists<point *const *, array<point *const>, array<const reference<point>>, array<const array<point>>, array<const fixed<reference<point>>>>);
static_assert(!exists<owned_array<point *const>, owned_array<const reference<point>>, owned_array<const array<point>>, owned_array<const owned_array<point>>>);
static_assert(!exists<fixed<point *const>, fixed<const reference<point>>, fixed<const array<point>>, fixed<const owned_array<point>>>);
//Shade has no `owned const ref`
static_assert(!exists<owned_array<const owned_reference<point>>, fixed<const owned_reference<point>>, owned_array<const fixed<owned_reference<point>>>>);

TEST(host_type_combinations, one_level) {
    type_table table;
    table.add<int32_t>("i32");
    table.add<point>("point");
    table.add<color>("color");
    table.add<point *>("ptr point");
    table.add<const point *>("const ptr point");
    table.add<reference<point>>("ref point");
    table.add<reference<const point>>("const ref point");
    table.add<reference<color>>("ref color");
    table.add<owned_reference<point>>("owned ref point");
    table.add<array<point>>("point[]");
    table.add<array<const point>>("const point[]");
    table.add<owned_array<point>>("owned point[]");
    table.add<owned_array<const point>>("owned const point[]");
    table.add<fixed<point>>("point[2]");
    table.check();
}

TEST(host_type_combinations, two_levels) {
    type_table table;
    table.add<point **>("ptr ptr point");
    table.add<const point *const *>("const ptr ptr point");
    table.add<const point **>("const ptr ptr point");

    table.add<array<point *>>("ptr point[]");
    table.add<array<const point *>>("const ptr point[]");
    table.add<array<const point *const>>("const ptr point[]");
    table.add<array<reference<point>>>("ref point[]");
    table.add<array<reference<const point>>>("const ref point[]");
    table.add<array<const reference<const point>>>("const ref point[]");
    table.add<array<array<point>>>("point[][]");
    table.add<array<const array<const point>>>("const point[][]");
    table.add<array<fixed<point>>>("point[][2]");
    table.add<array<const fixed<point>>>("const point[][2]");

    table.add<owned_array<point *>>("owned (ptr point)[]");
    table.add<owned_array<const point *>>("owned (const ptr point)[]");
    table.add<owned_array<reference<point>>>("owned (ref point)[]");
    table.add<owned_array<reference<const point>>>("owned (const ref point)[]");
    table.add<owned_array<owned_reference<point>>>("owned ref point[]");
    table.add<owned_array<owned_array<point>>>("owned point[][]");
    table.add<owned_array<const owned_array<const point>>>("owned const point[][]");
    table.add<owned_array<fixed<point>>>("owned point[][2]");
    table.add<owned_array<const fixed<point>>>("owned const point[][2]");

    table.add<fixed<point *>>("ptr point[2]");
    table.add<fixed<const point *>>("const ptr point[2]");
    table.add<fixed<reference<point>>>("ref point[2]");
    table.add<fixed<reference<const point>>>("const ref point[2]");
    table.add<fixed<owned_reference<point>>>("owned ref point[2]");
    table.add<fixed<array<point>>>("point[2][]");
    table.add<fixed<array<const point>>>("const point[2][]");
    table.add<fixed<owned_array<point>>>("owned point[2][]");
    table.add<fixed<owned_array<const point>>>("owned const point[2][]");
    table.add<fixed<fixed<point>>>("point[2][2]");
    table.check();
}

TEST(host_type_combinations, three_levels) {
    type_table table;
    table.add<point ***>("ptr ptr ptr point");
    table.add<array<point **>>("ptr ptr point[]");
    table.add<array<array<reference<point>>>>("ref point[][]");
    table.add<owned_array<owned_array<point *>>>("owned (ptr point)[][]");
    table.add<owned_array<owned_array<owned_reference<point>>>>("owned ref point[][]");
    table.add<owned_array<fixed<reference<point>>>>("owned (ref point)[][2]");
    table.add<owned_array<fixed<owned_reference<point>>>>("owned ref point[][2]");
    table.add<fixed<owned_array<owned_reference<point>>>>("owned ref point[2][]");
    table.add<fixed<array<reference<const point>>>>("const ref point[2][]");
    table.check();
}

TEST(host_type_combinations, owned_array_of_arrays_without_an_owner) {
    //these can only be the field of an instance
    const std::string_view source = "struct list<T> { owned T[] items; } struct user { list<i32[]> a; list<const i32[]> b; list<i32[2][]> c; }";
    runtime runtime;
    runtime.add_struct<list<array<int32_t>>>("list<i32[]>").field<&list<array<int32_t>>::items>("items");
    runtime.add_struct<list<array<const int32_t>>>("list<const i32[]>").field<&list<array<const int32_t>>::items>("items");
    runtime.add_struct<list<fixed<array<int32_t>>>>("list<i32[2][]>").field<&list<fixed<array<int32_t>>>::items>("items");
    EXPECT_EQ(load_program(runtime, source), "");
}

TEST(host_type_combinations, fields) {
    const std::string_view source = "struct point { i32 x; } struct holder { ptr point a; ptr ptr point b; ref point c; owned ref point d; ref point[] e; owned (ref point)[] f; owned ref point[2] g; owned (ptr point)[2][] h; }";
    runtime runtime;
    runtime.add_struct<point>("point").field<&point::x>("x");
    runtime.add_struct<holder>("holder").field<&holder::a>("a").field<&holder::b>("b").field<&holder::c>("c").field<&holder::d>("d").field<&holder::e>("e").field<&holder::f>("f").field<&holder::g>("g").field<&holder::h>("h");
    EXPECT_EQ(load_program(runtime, source), "");
}

TEST(host_type_combinations, results) {
    runtime runtime;
    runtime.add_struct<point>("point").field<&point::x>("x");
    ASSERT_EQ(load_program(runtime, "struct point { i32 x; } func a() -> ref point[] { return null; } func b() -> owned (ref point)[] { return null; } func c() -> ptr ptr point { return null; }"), "");
    EXPECT_TRUE(runtime.find_function<array<reference<point>>()>("a"));
    EXPECT_FALSE(runtime.find_function<owned_array<reference<point>>()>("a"));
    EXPECT_TRUE(runtime.find_function<owned_array<reference<point>>()>("b"));
    EXPECT_FALSE(runtime.find_function<owned_array<owned_reference<point>>()>("b"));
    EXPECT_TRUE(runtime.find_function<point **()>("c"));
}
