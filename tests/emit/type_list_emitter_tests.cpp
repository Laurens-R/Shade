//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <algorithm>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/enum_description.hpp>
#include <shared/bytecode/struct_description.hpp>

#include "emitted_source.hpp"

TEST(type_list_emitter, structs_and_enums) {
    const emitted_source source(R"(
module m {
    struct line { point from; const ref point to; i8 kind; ptr ptr color[2] colors; }
    private enum u16 color { red }
}
struct point { u8 a; f64 b; }
struct empty { }
enum size { small }
)");

    auto structs = source.program.structs;

    //the functions have their own tests
    for (auto &type : structs) {
        type.zero_value_function.reset();
    }

    EXPECT_EQ(structs, (std::vector<shade::struct_description>{
        {.path = "m::line", .size = 56, .alignment = 8, .fields = {
            {.name = "from", .type = "point", .offset = 0},
            {.name = "to", .type = "const ref point", .offset = 16},
            {.name = "kind", .type = "i8", .offset = 32},
            {.name = "colors", .type = "ptr ptr m::color[2]", .offset = 40}
        }, .has_zero_value = true},
        {.path = "point", .size = 16, .alignment = 8, .fields = {{.name = "a", .type = "u8", .offset = 0}, {.name = "b", .type = "f64", .offset = 8}}, .has_zero_value = true},
        {.path = "empty", .size = 0, .alignment = 1, .has_zero_value = true}
    }));
    EXPECT_EQ(source.program.enums, (std::vector<shade::enum_description>{{.path = "m::color", .integer_type = "u16"}, {.path = "size", .integer_type = "i32"}}));
}

TEST(type_list_emitter, only_instances_of_a_generic_struct) {
    const emitted_source source("struct box<T> { T value; } box<i32> a; box<box<u8>> b;");
    std::vector<std::string> paths;

    for (const auto &type : source.program.structs) {
        paths.push_back(type.path);
    }

    EXPECT_EQ(paths.size(), 3);
    EXPECT_TRUE(std::ranges::contains(paths, "box<i32>"));
    EXPECT_TRUE(std::ranges::contains(paths, "box<u8>"));
    EXPECT_TRUE(std::ranges::contains(paths, "box<box<u8>>"));
}

//the host cannot use any of these
TEST(type_list_emitter, types_with_a_simd_value_are_left_out) {
    const emitted_source source(R"(
struct particle { simd128<f32> place; }
struct group { particle[2] particles; }
struct node { ref node next; const ref particle value; }
struct plain { ref plain next; i32 value; }
struct callback { ref func(simd128<i32>) call; }

func with_simd(simd128<f32> v) { }
func with_array(simd128<f32>[] v) { }
func with_struct(ref particle p) { }
func with_function(ref func() -> simd128<f32> f) { }
func with_result() -> simd128<i32> { return simd128<i32>(); }
func number() -> i32 { return 1; }
)");
    ASSERT_EQ(source.program.structs.size(), 1);
    EXPECT_EQ(source.program.structs.front().path, "plain");
    ASSERT_EQ(source.program.callable_functions.size(), 1);
    EXPECT_EQ(source.program.callable_functions.front().declaration.path, "number");
    EXPECT_TRUE(source.program.function_types.empty());
}
