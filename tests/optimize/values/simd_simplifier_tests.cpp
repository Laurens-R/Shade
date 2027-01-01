//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_type.hpp>
#include <tests/optimize/values/simplified_value.hpp>

using shade::bytecode_type;

TEST(simd_simplifier, splat_of_a_constant) {
    EXPECT_EQ(simplify_value(bytecode_type::i16, bytecode_type::i16x8, [](built_function &test) {
        auto &builder = test.builder;
        //the addition becomes a constant first
        const auto number = builder.integers.add(builder.constants.integer(bytecode_type::i16, 3), builder.constants.integer(bytecode_type::i16, 4));
        const auto value = builder.simd.splat(bytecode_type::i16x8, number);

        return value;
    }), "%2 = simd_constant i16x8 0\nreturn %2\n");

    EXPECT_EQ(simplify_value(bytecode_type::i16, bytecode_type::i16x8, [](built_function &test) { return test.builder.simd.splat(bytecode_type::i16x8, test.parameter(0)); }), "%2 = simd_splat i16x8 %0\nreturn %2\n");
}

TEST(simd_simplifier, reinterpret_twice) {
    EXPECT_EQ(simplify_value(bytecode_type::f32x4, bytecode_type::i8x16, [](built_function &test) {
        auto &simd = test.builder.simd;

        return simd.reinterpret(simd.reinterpret(simd.reinterpret(test.parameter(0), bytecode_type::i32x4), bytecode_type::i64x2), bytecode_type::i8x16);
    }), "%2 = simd_reinterpret i8x16 %0\nreturn %2\n");

    //back to the first type
    EXPECT_EQ(simplify_value(bytecode_type::f32x4, bytecode_type::f32x4, [](built_function &test) { return test.builder.simd.reinterpret(test.builder.simd.reinterpret(test.parameter(0), bytecode_type::i32x4), bytecode_type::f32x4); }), "return %0\n");
}
