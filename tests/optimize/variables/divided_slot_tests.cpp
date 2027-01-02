//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/variables/divided_slot.hpp>
#include <shared/bytecode/bytecode_type.hpp>

using shade::bytecode_type;
using shade::copied_part;
using shade::divided_slot;

using enum divided_slot::addition;

TEST(divided_slot, parts_next_to_each_other) {
    divided_slot slot;
    EXPECT_EQ(slot.add(8, bytecode_type::i32), added);
    EXPECT_EQ(slot.add(0, bytecode_type::i64), added);
    EXPECT_EQ(slot.add(12, bytecode_type::f32), added);
    EXPECT_EQ(slot.add(8, bytecode_type::i32), known);

    EXPECT_EQ(slot.get_parts(0, 16), (std::vector<copied_part>{{0, bytecode_type::i64}, {8, bytecode_type::i32}, {12, bytecode_type::f32}}));
    EXPECT_EQ(slot.get_parts(8, 12), (std::vector<copied_part>{{0, bytecode_type::i32}}));
}

TEST(divided_slot, parts_that_overlap) {
    divided_slot slot;
    EXPECT_EQ(slot.add(4, bytecode_type::i64), added);
    EXPECT_EQ(slot.add(0, bytecode_type::i64), impossible);
    EXPECT_EQ(slot.add(8, bytecode_type::i64), impossible);
    EXPECT_EQ(slot.add(4, bytecode_type::f64), impossible);
    EXPECT_EQ(slot.add(8, bytecode_type::i8), impossible);
    EXPECT_EQ(slot.add(4, bytecode_type::i32), impossible);

    EXPECT_EQ(slot.get_parts(0, 16), (std::vector<copied_part>{{4, bytecode_type::i64}}));
}

TEST(divided_slot, elements_of_a_simd_value) {
    divided_slot slot;
    EXPECT_EQ(slot.add(4, bytecode_type::f32), added);
    EXPECT_EQ(slot.add(0, bytecode_type::f32), added);
    EXPECT_EQ(slot.add(0, bytecode_type::f32x4), added);
    EXPECT_EQ(slot.add(12, bytecode_type::f32), known);
    EXPECT_EQ(slot.add(0, bytecode_type::f32), known);
    EXPECT_EQ(slot.add(8, bytecode_type::i32), impossible);

    EXPECT_EQ(slot.get_parts(0, 16), (std::vector<copied_part>{{0, bytecode_type::f32x4}}));
}

TEST(divided_slot, place_inside_a_part) {
    divided_slot slot;
    EXPECT_EQ(slot.add(4, bytecode_type::i32), added);

    EXPECT_FALSE(slot.is_inside_part(0));
    EXPECT_FALSE(slot.is_inside_part(4));
    EXPECT_TRUE(slot.is_inside_part(5));
    EXPECT_TRUE(slot.is_inside_part(7));
    EXPECT_FALSE(slot.is_inside_part(8));
}

TEST(divided_slot, missing_parts) {
    divided_slot slot;
    EXPECT_EQ(slot.add(16, bytecode_type::i8), added);
    EXPECT_EQ(slot.find_missing_part(0, 24), (copied_part{0, bytecode_type::i64}));
    EXPECT_EQ(slot.find_missing_part(9, 24), (copied_part{9, bytecode_type::i32}));
    EXPECT_EQ(slot.find_missing_part(13, 24), (copied_part{13, bytecode_type::i16}));
    EXPECT_EQ(slot.find_missing_part(16, 24), (copied_part{17, bytecode_type::i32}));
    EXPECT_EQ(slot.find_missing_part(16, 17), std::nullopt);
}
