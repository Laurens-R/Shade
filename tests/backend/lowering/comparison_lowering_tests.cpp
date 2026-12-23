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

TEST(comparison_lowering, equal) {
    const binary_instruction compare = [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.comparisons.equal(left, right);
    };

    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::boolean, 1, 0x80, compare), 0);
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::boolean, 1, 1, compare), 1);
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::boolean, 0x80, 1, compare), 0);
}

TEST(comparison_lowering, not_equal) {
    const binary_instruction compare = [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.comparisons.not_equal(left, right);
    };

    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::boolean, 1, 0x80, compare), 1);
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::boolean, 1, 1, compare), 0);
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::boolean, 0x80, 1, compare), 1);
}

TEST(comparison_lowering, less_signed) {
    const binary_instruction compare = [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.comparisons.less_signed(left, right);
    };

    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::boolean, 1, 0x80, compare), 0);
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::boolean, 1, 1, compare), 0);
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::boolean, 0x80, 1, compare), 1);
}

TEST(comparison_lowering, less_equal_signed) {
    const binary_instruction compare = [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.comparisons.less_equal_signed(left, right);
    };

    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::boolean, 1, 0x80, compare), 0);
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::boolean, 1, 1, compare), 1);
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::boolean, 0x80, 1, compare), 1);
}

TEST(comparison_lowering, less_unsigned) {
    const binary_instruction compare = [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.comparisons.less_unsigned(left, right);
    };

    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::boolean, 1, 0x80, compare), 1);
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::boolean, 1, 1, compare), 0);
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::boolean, 0x80, 1, compare), 0);
}

TEST(comparison_lowering, less_equal_unsigned) {
    const binary_instruction compare = [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.comparisons.less_equal_unsigned(left, right);
    };

    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::boolean, 1, 0x80, compare), 1);
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::boolean, 1, 1, compare), 1);
    EXPECT_EQ(calculate(bytecode_type::i8, bytecode_type::boolean, 0x80, 1, compare), 0);
}

TEST(comparison_lowering, float_equal) {
    const binary_instruction compare = [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.comparisons.float_equal(left, right);
    };

    EXPECT_EQ(calculate(bytecode_type::f64, bytecode_type::boolean, std::bit_cast<uint64_t>(1.0), std::bit_cast<uint64_t>(2.0), compare), 0);
    EXPECT_EQ(calculate(bytecode_type::f64, bytecode_type::boolean, std::bit_cast<uint64_t>(1.0), std::bit_cast<uint64_t>(1.0), compare), 1);
    EXPECT_EQ(calculate(bytecode_type::f64, bytecode_type::boolean, std::bit_cast<uint64_t>(2.0), std::bit_cast<uint64_t>(1.0), compare), 0);
}

TEST(comparison_lowering, float_not_equal) {
    const binary_instruction compare = [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.comparisons.float_not_equal(left, right);
    };

    EXPECT_EQ(calculate(bytecode_type::f64, bytecode_type::boolean, std::bit_cast<uint64_t>(1.0), std::bit_cast<uint64_t>(2.0), compare), 1);
    EXPECT_EQ(calculate(bytecode_type::f64, bytecode_type::boolean, std::bit_cast<uint64_t>(1.0), std::bit_cast<uint64_t>(1.0), compare), 0);
    EXPECT_EQ(calculate(bytecode_type::f64, bytecode_type::boolean, std::bit_cast<uint64_t>(2.0), std::bit_cast<uint64_t>(1.0), compare), 1);
}

TEST(comparison_lowering, float_less) {
    const binary_instruction compare = [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.comparisons.float_less(left, right);
    };

    EXPECT_EQ(calculate(bytecode_type::f64, bytecode_type::boolean, std::bit_cast<uint64_t>(1.0), std::bit_cast<uint64_t>(2.0), compare), 1);
    EXPECT_EQ(calculate(bytecode_type::f64, bytecode_type::boolean, std::bit_cast<uint64_t>(1.0), std::bit_cast<uint64_t>(1.0), compare), 0);
    EXPECT_EQ(calculate(bytecode_type::f64, bytecode_type::boolean, std::bit_cast<uint64_t>(2.0), std::bit_cast<uint64_t>(1.0), compare), 0);
}

TEST(comparison_lowering, float_less_equal) {
    const binary_instruction compare = [](function_builder &builder, const shade::register_number left, const shade::register_number right) {
        return builder.comparisons.float_less_equal(left, right);
    };

    EXPECT_EQ(calculate(bytecode_type::f64, bytecode_type::boolean, std::bit_cast<uint64_t>(1.0), std::bit_cast<uint64_t>(2.0), compare), 1);
    EXPECT_EQ(calculate(bytecode_type::f64, bytecode_type::boolean, std::bit_cast<uint64_t>(1.0), std::bit_cast<uint64_t>(1.0), compare), 1);
    EXPECT_EQ(calculate(bytecode_type::f64, bytecode_type::boolean, std::bit_cast<uint64_t>(2.0), std::bit_cast<uint64_t>(1.0), compare), 0);
}

TEST(comparison_lowering, logical_not) {
    const binary_instruction invert = [](function_builder &builder, const shade::register_number left, const shade::register_number) {
        return builder.comparisons.logical_not(left);
    };

    EXPECT_EQ(calculate(bytecode_type::boolean, bytecode_type::boolean, 0, 0, invert), 1);
    EXPECT_EQ(calculate(bytecode_type::boolean, bytecode_type::boolean, 1, 0, invert), 0);
}
