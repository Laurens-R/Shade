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

TEST(float_lowering, add) {
    EXPECT_EQ(calculate(bytecode_type::f64, bytecode_type::f64, std::bit_cast<uint64_t>(5.5), std::bit_cast<uint64_t>(2.0), [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.floats.add(left, right);
    }), std::bit_cast<uint64_t>(7.5));
}

TEST(float_lowering, subtract) {
    EXPECT_EQ(calculate(bytecode_type::f64, bytecode_type::f64, std::bit_cast<uint64_t>(5.5), std::bit_cast<uint64_t>(2.0), [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.floats.subtract(left, right);
    }), std::bit_cast<uint64_t>(3.5));
}

TEST(float_lowering, multiply) {
    EXPECT_EQ(calculate(bytecode_type::f64, bytecode_type::f64, std::bit_cast<uint64_t>(5.5), std::bit_cast<uint64_t>(2.0), [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.floats.multiply(left, right);
    }), std::bit_cast<uint64_t>(11.0));
}

TEST(float_lowering, divide) {
    EXPECT_EQ(calculate(bytecode_type::f64, bytecode_type::f64, std::bit_cast<uint64_t>(5.5), std::bit_cast<uint64_t>(2.0), [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.floats.divide(left, right);
    }), std::bit_cast<uint64_t>(2.75));
}

TEST(float_lowering, remainder) {
    EXPECT_EQ(calculate(bytecode_type::f64, bytecode_type::f64, std::bit_cast<uint64_t>(5.5), std::bit_cast<uint64_t>(2.0), [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.floats.remainder(left, right);
    }), std::bit_cast<uint64_t>(1.5));
}

TEST(float_lowering, negate) {
    EXPECT_EQ(calculate(bytecode_type::f64, bytecode_type::f64, std::bit_cast<uint64_t>(5.5), 0, [](function_builder &builder, const shade::register_number left, const shade::register_number) {
        return builder.floats.negate(left);
    }), std::bit_cast<uint64_t>(-5.5));
}
