//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <bit>
#include <cstdint>
#include <functional>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>

#include "../executed_program.hpp"

using shade::block_number;
using shade::bytecode_type;
using shade::function_builder;

//the operations have tests of their own, so these only show that each instruction becomes the right one
namespace {
    using binary_instruction = std::function<shade::register_number(function_builder &, shade::register_number, shade::register_number)>;

    /// Runs one instruction with the two parameters of a function as its operands.
    uint64_t calculate(const bytecode_type type, const bytecode_type result_type, const uint64_t left, const uint64_t right, const binary_instruction &add_instruction) {
        executed_program program;
        const auto function = program.add_function({.parameters = {type, type}, .results = {result_type}});
        function_builder builder(program.program, function);
        builder.block_ends.return_values({add_instruction(builder, builder.get_parameter(block_number{0}, 0), builder.get_parameter(block_number{0}, 1))});
        program.generate();

        return program.run({left, right})[0];
    }
}

TEST(integer_lowering, add) {
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::i8, 100, 7, [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.integers.add(left, right);
    }), 107);
}

TEST(integer_lowering, subtract) {
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::i8, 100, 7, [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.integers.subtract(left, right);
    }), 93);
}

TEST(integer_lowering, multiply) {
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::i8, 100, 7, [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.integers.multiply(left, right);
    }), 0xBC);
}

TEST(integer_lowering, divide_signed) {
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::i8, 0x9C, 7, [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.integers.divide_signed(left, right);
    }), 0xF2);
}

TEST(integer_lowering, divide_unsigned) {
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::i8, 0x9C, 7, [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.integers.divide_unsigned(left, right);
    }), 22);
}

TEST(integer_lowering, remainder_signed) {
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::i8, 0x9C, 7, [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.integers.remainder_signed(left, right);
    }), 0xFE);
}

TEST(integer_lowering, remainder_unsigned) {
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::i8, 0x9C, 7, [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.integers.remainder_unsigned(left, right);
    }), 2);
}

TEST(integer_lowering, bitwise_and) {
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::i8, 12, 10, [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.integers.bitwise_and(left, right);
    }), 8);
}

TEST(integer_lowering, bitwise_or) {
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::i8, 12, 10, [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.integers.bitwise_or(left, right);
    }), 14);
}

TEST(integer_lowering, bitwise_xor) {
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::i8, 12, 10, [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.integers.bitwise_xor(left, right);
    }), 6);
}

TEST(integer_lowering, shift_left) {
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::i8, 0x81, 1, [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.integers.shift_left(left, right);
    }), 2);
}

TEST(integer_lowering, shift_right_signed) {
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::i8, 0x81, 1, [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.integers.shift_right_signed(left, right);
    }), 0xC0);
}

TEST(integer_lowering, shift_right_unsigned) {
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::i8, 0x81, 1, [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.integers.shift_right_unsigned(left, right);
    }), 0x40);
}

TEST(integer_lowering, negate) {
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::i8, 5, 0, [](function_builder &builder, const shade::register_number left, const shade::register_number) {
        return builder.integers.negate(left);
    }), 0xFB);
}

TEST(integer_lowering, bitwise_not) {
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::i8, 5, 0, [](function_builder &builder, const shade::register_number left, const shade::register_number) {
        return builder.integers.bitwise_not(left);
    }), 0xFA);
}
