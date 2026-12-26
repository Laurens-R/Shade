//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstdint>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <tests/optimize/values/simplified_value.hpp>

using shade::bytecode_type;
using shade::function_builder;
using shade::register_number;

namespace {
    using method = register_number (*)(function_builder &, register_number, register_number);

    std::string calculate(const method add_instruction, const uint64_t constant, const bool is_first = false) {
        return simplify_value(bytecode_type::i8, bytecode_type::i8, [&](built_function &test) {
            const auto value = test.builder.constants.integer(bytecode_type::i8, constant);

            return is_first ? add_instruction(test.builder, value, test.parameter(0)) : add_instruction(test.builder, test.parameter(0), value);
        });
    }

    constexpr method add = [](function_builder &builder, const register_number left, const register_number right) { return builder.integers.add(left, right); };
    constexpr method subtract = [](function_builder &builder, const register_number left, const register_number right) { return builder.integers.subtract(left, right); };
    constexpr method multiply = [](function_builder &builder, const register_number left, const register_number right) { return builder.integers.multiply(left, right); };
    constexpr method divide = [](function_builder &builder, const register_number left, const register_number right) { return builder.integers.divide_signed(left, right); };
    constexpr method bitwise_and = [](function_builder &builder, const register_number left, const register_number right) { return builder.integers.bitwise_and(left, right); };
    constexpr method bitwise_or = [](function_builder &builder, const register_number left, const register_number right) { return builder.integers.bitwise_or(left, right); };
    constexpr method shift_left = [](function_builder &builder, const register_number left, const register_number right) { return builder.integers.shift_left(left, right); };
}

TEST(neutral_operand_remover, second_operand) {
    EXPECT_EQ(calculate(add, 0), "return %0\n");
    EXPECT_EQ(calculate(subtract, 0), "return %0\n");
    EXPECT_EQ(calculate(multiply, 1), "return %0\n");
    EXPECT_EQ(calculate(divide, 1), "return %0\n");
    EXPECT_EQ(calculate(bitwise_and, 0xFF), "return %0\n");
    EXPECT_EQ(calculate(bitwise_or, 0), "return %0\n");
    //a shift of an i8 only looks at three bits
    EXPECT_EQ(calculate(shift_left, 8), "return %0\n");
}

TEST(neutral_operand_remover, first_operand) {
    EXPECT_EQ(calculate(add, 0, true), "return %0\n");
    EXPECT_EQ(calculate(multiply, 1, true), "return %0\n");
    EXPECT_EQ(calculate(subtract, 0, true), "%2 = constant i8 0\n%3 = subtract i8 %2, %0\nreturn %3\n");
    EXPECT_EQ(calculate(divide, 1, true), "%2 = constant i8 1\n%3 = divide_signed i8 %2, %0\nreturn %3\n");
}

TEST(neutral_operand_remover, other_values_stay) {
    EXPECT_EQ(calculate(bitwise_and, 0x7F), "%2 = constant i8 127\n%3 = bitwise_and i8 %0, %2\nreturn %3\n");
    EXPECT_EQ(calculate(shift_left, 1), "%2 = constant i8 1\n%3 = shift_left i8 %0, %2\nreturn %3\n");
}

//x + 0.0 is not x if x is -0
TEST(neutral_operand_remover, floating_point_stays) {
    EXPECT_EQ(simplify_value(bytecode_type::f64, bytecode_type::f64, [](built_function &test) {
        return test.builder.floats.add(test.parameter(0), test.builder.constants.floating_point(bytecode_type::f64, 0));
    }), "%2 = constant f64 0\n%3 = float_add f64 %0, %2\nreturn %3\n");
}
