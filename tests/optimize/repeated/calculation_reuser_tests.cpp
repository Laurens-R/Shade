//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/repeated/repetition_remover.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/optimized_function.hpp>
#include <tests/optimize/repeated/repeated_code.hpp>

using shade::bytecode_type;
using shade::repetition_remover;

//the operands of the second multiplication are only equal after the additions have been
TEST(calculation_reuser, equal_calculations_in_a_block) {
    EXPECT_EQ(remove_repetitions({.parameters = {bytecode_type::i32, bytecode_type::i32}}, [](built_function &test) {
        for (int count = 0; count < 2; ++count) {
            const auto sum = test.builder.integers.add(test.parameter(0), test.parameter(1));
            test.builder.integers.multiply(sum, test.parameter(1));
        }
    }), "%2 = add i32 %0, %1\n%3 = multiply i32 %2, %1\n");
}

TEST(calculation_reuser, different_calculations_stay) {
    EXPECT_EQ(remove_repetitions({.parameters = {bytecode_type::i32, bytecode_type::i32}}, [](built_function &test) {
        auto &builder = test.builder;
        builder.integers.subtract(test.parameter(0), test.parameter(1));
        builder.integers.subtract(test.parameter(1), test.parameter(0));
        builder.constants.integer(bytecode_type::i32, 1);
        builder.constants.integer(bytecode_type::i64, 1);
        builder.constants.integer(bytecode_type::i32, 2);
        builder.conversions.extend_signed(test.parameter(0), bytecode_type::i64);
        builder.conversions.extend_unsigned(test.parameter(0), bytecode_type::i64);
    }), "%2 = subtract i32 %0, %1\n%3 = subtract i32 %1, %0\n%4 = constant i32 1\n%5 = constant i64 1\n%6 = constant i32 2\n%7 = extend_signed i64 %0\n%8 = extend_unsigned i64 %0\n");
}

//the calculation of block 0 has always run before the others, but that of block 1 not before block 2
TEST(calculation_reuser, only_from_a_block_that_dominates) {
    built_function test({.parameters = {bytecode_type::boolean, bytecode_type::i32}, .results = {bytecode_type::i32}});
    auto &builder = test.builder;
    const auto first = builder.add_block();
    const auto second = builder.add_block();
    builder.integers.negate(test.parameter(1));
    builder.block_ends.branch(test.parameter(0), {.block = first, .arguments = {}}, {.block = second, .arguments = {}});

    for (const auto block : {first, second}) {
        builder.set_block(block);
        const auto negated = builder.integers.negate(test.parameter(1));
        builder.block_ends.return_values({builder.integers.add(negated, builder.integers.bitwise_not(test.parameter(1)))});
    }

    expect_optimized(test.program, repetition_remover::run, R"(

  block 0 (%0: bool, %1: i32):
    %2 = negate i32 %1
    branch %0, block 1, block 2

  block 1:
    %3 = bitwise_not i32 %1
    %4 = add i32 %2, %3
    return %4

  block 2:
    %5 = bitwise_not i32 %1
    %6 = add i32 %2, %5
    return %6
)");
}

//only the last value differs
TEST(calculation_reuser, equal_selects) {
    EXPECT_EQ(remove_repetitions({.parameters = {bytecode_type::boolean, bytecode_type::i32, bytecode_type::i32}}, [](built_function &test) {
        test.builder.comparisons.select(test.parameter(0), test.parameter(1), test.parameter(2));
        test.builder.comparisons.select(test.parameter(0), test.parameter(1), test.parameter(1));
        test.builder.comparisons.select(test.parameter(0), test.parameter(1), test.parameter(2));
    }), "%3 = select i32 %0, %1, %2\n%4 = select i32 %0, %1, %1\n");
}

TEST(calculation_reuser, comparison_for_a_select_stays) {
    EXPECT_EQ(remove_repetitions({.parameters = {bytecode_type::i32, bytecode_type::i32}}, [](built_function &test) {
        auto &comparisons = test.builder.comparisons;
        comparisons.less_signed(test.parameter(0), test.parameter(1));
        comparisons.select(comparisons.less_signed(test.parameter(0), test.parameter(1)), test.parameter(0), test.parameter(1));
    }), "%2 = less_signed i32 %0, %1\n%3 = less_signed i32 %0, %1\n%4 = select i32 %3, %0, %1\n");
}

//the backend makes one jump of these
TEST(calculation_reuser, comparison_for_a_branch_stays) {
    built_function test({.parameters = {bytecode_type::i32}, .results = {bytecode_type::boolean}});
    auto &builder = test.builder;
    const auto end = builder.add_block();
    const auto other = builder.add_block();
    const auto first = builder.comparisons.equal(test.parameter(0), test.parameter(0));
    const auto second = builder.comparisons.equal(test.parameter(0), test.parameter(0));
    builder.block_ends.branch(second, {.block = end, .arguments = {}}, {.block = other, .arguments = {}});

    for (const auto block : {end, other}) {
        builder.set_block(block);
        builder.block_ends.return_values({first});
    }

    expect_optimized(test.program, repetition_remover::run, R"(

  block 0 (%0: i32):
    %1 = equal i32 %0, %0
    %2 = equal i32 %0, %0
    branch %2, block 1, block 2

  block 1:
    return %1

  block 2:
    return %1
)");
}
