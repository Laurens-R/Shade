//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/simd_data.hpp>
#include <shared/bytecode/simd_shape.hpp>

using shade::bytecode_type;
using shade::simd_shape;

namespace {
    struct type_case {
        bytecode_type type;
        std::string_view name;
        simd_shape shape;
    };

    const std::vector<type_case> type_cases = {
        {bytecode_type::i8x16, "i8x16", {.element = bytecode_type::i8, .element_count = 16, .size = 16, .mask = bytecode_type::i8x16}},
        {bytecode_type::i16x8, "i16x8", {.element = bytecode_type::i16, .element_count = 8, .size = 16, .mask = bytecode_type::i16x8}},
        {bytecode_type::i32x4, "i32x4", {.element = bytecode_type::i32, .element_count = 4, .size = 16, .mask = bytecode_type::i32x4}},
        {bytecode_type::i64x2, "i64x2", {.element = bytecode_type::i64, .element_count = 2, .size = 16, .mask = bytecode_type::i64x2}},
        {bytecode_type::f32x4, "f32x4", {.element = bytecode_type::f32, .element_count = 4, .size = 16, .mask = bytecode_type::i32x4}},
        {bytecode_type::f64x2, "f64x2", {.element = bytecode_type::f64, .element_count = 2, .size = 16, .mask = bytecode_type::i64x2}},
        {bytecode_type::i8x32, "i8x32", {.element = bytecode_type::i8, .element_count = 32, .size = 32, .mask = bytecode_type::i8x32}},
        {bytecode_type::i16x16, "i16x16", {.element = bytecode_type::i16, .element_count = 16, .size = 32, .mask = bytecode_type::i16x16}},
        {bytecode_type::i32x8, "i32x8", {.element = bytecode_type::i32, .element_count = 8, .size = 32, .mask = bytecode_type::i32x8}},
        {bytecode_type::i64x4, "i64x4", {.element = bytecode_type::i64, .element_count = 4, .size = 32, .mask = bytecode_type::i64x4}},
        {bytecode_type::f32x8, "f32x8", {.element = bytecode_type::f32, .element_count = 8, .size = 32, .mask = bytecode_type::i32x8}},
        {bytecode_type::f64x4, "f64x4", {.element = bytecode_type::f64, .element_count = 4, .size = 32, .mask = bytecode_type::i64x4}}
    };
}

TEST(simd_shape, each_type) {
    size_t simd_type_count = 0;

    for (size_t index = 0; index < shade::bytecode_type_count; ++index) {
        simd_type_count += shade::is_simd(static_cast<bytecode_type>(index)) ? 1 : 0;
    }

    EXPECT_EQ(simd_type_count, type_cases.size());

    for (const auto &[type, name, shape] : type_cases) {
        SCOPED_TRACE(name);
        EXPECT_TRUE(shade::is_simd(type));
        EXPECT_FALSE(shade::is_integer(type));
        EXPECT_FALSE(shade::is_floating_point(type));
        EXPECT_EQ(shade::get_name(type), name);
        EXPECT_EQ(shade::get_size(type), shape.size);
        EXPECT_EQ(shade::get_simd_shape(type), shape);
        EXPECT_EQ(shade::get_simd_type(shape.element, shape.size), type);
    }
}

TEST(simd_data, equal_rows_have_the_same_number) {
    shade::simd_data data;
    const std::vector<uint8_t> row = {0, 4, 1, 5};
    const std::vector<uint8_t> other_row = {0, 4, 1};

    EXPECT_EQ(data.add(row), shade::simd_data_number{0});
    EXPECT_EQ(data.add(other_row), shade::simd_data_number{1});
    EXPECT_EQ(data.add(std::vector(row)), shade::simd_data_number{0});
    EXPECT_EQ(data.rows, (std::vector{row, other_row}));
    EXPECT_EQ(data.get(shade::simd_data_number{1}), other_row);
}

TEST(simd_data, elements_of_a_row) {
    std::vector<uint8_t> row(16);
    shade::simd_data::write_element(row, bytecode_type::i16, 1, 0x1234);
    //only the lowest bits fit
    shade::simd_data::write_element(row, bytecode_type::i16, 7, 0xABCDEF);
    EXPECT_EQ(row, (std::vector<uint8_t>{0, 0, 0x34, 0x12, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xEF, 0xCD}));

    EXPECT_EQ(shade::simd_data::create_repeated_row(bytecode_type::i64x2, 0x102), (std::vector<uint8_t>{2, 1, 0, 0, 0, 0, 0, 0, 2, 1, 0, 0, 0, 0, 0, 0}));
    EXPECT_EQ(shade::simd_data::create_repeated_row(bytecode_type::i8x32, 0xFF), std::vector<uint8_t>(32, 0xFF));
}
