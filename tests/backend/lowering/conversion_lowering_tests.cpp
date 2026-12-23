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

TEST(conversion_lowering, extend_signed) {
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::i32, 0x80, 0, [](function_builder &builder, const shade::register_number value, const shade::register_number) {
        return builder.conversions.extend_signed(value, bytecode_type::i32);
    }), 0xFFFF'FF80);
}

TEST(conversion_lowering, extend_unsigned) {
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::i32, 0x80, 0, [](function_builder &builder, const shade::register_number value, const shade::register_number) {
        return builder.conversions.extend_unsigned(value, bytecode_type::i32);
    }), 0x80);
}

TEST(conversion_lowering, truncate) {
    EXPECT_EQ(calculate(bytecode_type::i32, bytecode_type::i8, 0x1234, 0, [](function_builder &builder, const shade::register_number value, const shade::register_number) {
        return builder.conversions.truncate(value, bytecode_type::i8);
    }), 0x34);
}

TEST(conversion_lowering, signed_to_float) {
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::f64, 0xFF, 0, [](function_builder &builder, const shade::register_number value, const shade::register_number) {
        return builder.conversions.signed_to_float(value, bytecode_type::f64);
    }), std::bit_cast<uint64_t>(-1.0));
}

TEST(conversion_lowering, unsigned_to_float) {
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::f64, 0xFF, 0, [](function_builder &builder, const shade::register_number value, const shade::register_number) {
        return builder.conversions.unsigned_to_float(value, bytecode_type::f64);
    }), std::bit_cast<uint64_t>(255.0));
}

TEST(conversion_lowering, float_to_signed) {
    EXPECT_EQ(calculate(bytecode_type::f64, bytecode_type::i8, std::bit_cast<uint64_t>(-200.0), 0, [](function_builder &builder, const shade::register_number value, const shade::register_number) {
        return builder.conversions.float_to_signed(value, bytecode_type::i8);
    }), 0x80);
}

TEST(conversion_lowering, float_to_unsigned) {
    EXPECT_EQ(calculate(bytecode_type::f64, bytecode_type::i8, std::bit_cast<uint64_t>(-200.0), 0, [](function_builder &builder, const shade::register_number value, const shade::register_number) {
        return builder.conversions.float_to_unsigned(value, bytecode_type::i8);
    }), 0);
}

TEST(conversion_lowering, float_extend) {
    EXPECT_EQ(calculate(bytecode_type::f32, bytecode_type::f64, std::bit_cast<uint32_t>(1.5F), 0, [](function_builder &builder, const shade::register_number value, const shade::register_number) {
        return builder.conversions.float_extend(value);
    }), std::bit_cast<uint64_t>(1.5));
}

TEST(conversion_lowering, float_truncate) {
    EXPECT_EQ(calculate(bytecode_type::f64, bytecode_type::f32, std::bit_cast<uint64_t>(1.5), 0, [](function_builder &builder, const shade::register_number value, const shade::register_number) {
        return builder.conversions.float_truncate(value);
    }), std::bit_cast<uint32_t>(1.5F));
}

TEST(conversion_lowering, integer_to_address) {
    EXPECT_EQ(calculate(bytecode_type::i64, bytecode_type::address, 0x1234'5678'9ABC, 0, [](function_builder &builder, const shade::register_number value, const shade::register_number) {
        return builder.conversions.integer_to_address(value);
    }), 0x1234'5678'9ABC);
}

TEST(conversion_lowering, bool_to_the_smallest_integer) {
    EXPECT_EQ(calculate(bytecode_type::boolean, bytecode_type::i8, 1, 0, [](function_builder &builder, const shade::register_number value, const shade::register_number) {
        return builder.conversions.extend_unsigned(value, bytecode_type::i8);
    }), 1);
}
