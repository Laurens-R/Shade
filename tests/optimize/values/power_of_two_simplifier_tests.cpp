//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_type.hpp>
#include <tests/optimize/values/simplified_value.hpp>

using shade::bytecode_type;

TEST(power_of_two_simplifier, multiplication) {
    EXPECT_EQ(simplify_value(bytecode_type::i32, bytecode_type::i32, [](built_function &test) {
        return test.builder.integers.multiply(test.parameter(0), test.builder.constants.integer(bytecode_type::i32, 8));
    }), "%2 = constant i32 3\n%3 = shift_left i32 %0, %2\nreturn %3\n");

    EXPECT_EQ(simplify_value(bytecode_type::i32, bytecode_type::i32, [](built_function &test) {
        return test.builder.integers.multiply(test.builder.constants.integer(bytecode_type::i32, 0x8000'0000), test.parameter(0));
    }), "%2 = constant i32 31\n%3 = shift_left i32 %0, %2\nreturn %3\n");
}

TEST(power_of_two_simplifier, unsigned_division_and_remainder) {
    EXPECT_EQ(simplify_value(bytecode_type::i64, bytecode_type::i64, [](built_function &test) {
        return test.builder.integers.divide_unsigned(test.parameter(0), test.builder.constants.integer(bytecode_type::i64, 16));
    }), "%2 = constant i64 4\n%3 = shift_right_unsigned i64 %0, %2\nreturn %3\n");

    EXPECT_EQ(simplify_value(bytecode_type::i64, bytecode_type::i64, [](built_function &test) {
        return test.builder.integers.remainder_unsigned(test.parameter(0), test.builder.constants.integer(bytecode_type::i64, 16));
    }), "%2 = constant i64 15\n%3 = bitwise_and i64 %0, %2\nreturn %3\n");
}

//a signed division rounds towards zero, and a shift does not
TEST(power_of_two_simplifier, others_stay) {
    EXPECT_EQ(simplify_value(bytecode_type::i32, bytecode_type::i32, [](built_function &test) {
        return test.builder.integers.divide_signed(test.parameter(0), test.builder.constants.integer(bytecode_type::i32, 8));
    }), "%2 = constant i32 8\n%3 = divide_signed i32 %0, %2\nreturn %3\n");

    EXPECT_EQ(simplify_value(bytecode_type::i32, bytecode_type::i32, [](built_function &test) {
        return test.builder.integers.multiply(test.parameter(0), test.builder.constants.integer(bytecode_type::i32, 6));
    }), "%2 = constant i32 6\n%3 = multiply i32 %0, %2\nreturn %3\n");

    EXPECT_EQ(simplify_value(bytecode_type::i32, bytecode_type::i32, [](built_function &test) {
        return test.builder.integers.divide_unsigned(test.builder.constants.integer(bytecode_type::i32, 8), test.parameter(0));
    }), "%2 = constant i32 8\n%3 = divide_unsigned i32 %2, %0\nreturn %3\n");
}

TEST(power_of_two_simplifier, function_without_room_stays) {
    EXPECT_EQ(simplify_value(bytecode_type::i32, bytecode_type::i32, [](built_function &test) {
        return test.builder.integers.multiply(test.parameter(0), test.builder.constants.integer(bytecode_type::i32, 8));
    }, 0), "%2 = constant i32 8\n%3 = multiply i32 %0, %2\nreturn %3\n");
}
