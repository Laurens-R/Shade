//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_size.hpp>
#include <shared/limits.hpp>
#include <shared/bytecode/bytecode_type.hpp>

#include "built_function.hpp"

using shade::bytecode_size;
using shade::bytecode_type;

TEST(bytecode_size, instructions_and_operands) {
    built_function test({.parameters = {bytecode_type::i32, bytecode_type::i32}, .results = {bytecode_type::i32}});
    const auto sum = test.builder.integers.add(test.parameter(0), test.parameter(1));
    EXPECT_EQ(bytecode_size::get_size(test.function()), 3);

    test.builder.block_ends.return_values({sum});
    EXPECT_EQ(bytecode_size::get_size(test.function()), 5);
}

TEST(bytecode_size, arguments_of_blocks) {
    built_function test({.parameters = {bytecode_type::i32}});
    const auto next = test.builder.add_block({bytecode_type::i32, bytecode_type::i32});
    test.builder.block_ends.jump(next, {test.parameter(0), test.parameter(0)});
    test.builder.set_block(next);
    test.builder.block_ends.return_values();

    EXPECT_EQ(bytecode_size::get_size(test.function()), 4);
}

TEST(bytecode_size, object_of_a_call) {
    built_function test({.parameters = {bytecode_type::i32}, .has_object = true});
    test.program.files = {"main.shade"};
    test.builder.calls.call(shade::function_number{0}, {test.parameter(0), test.parameter(1)});
    //the call and its two operands
    EXPECT_EQ(bytecode_size::get_size(test.function()), 3);

    test.program.signatures.push_back(test.function().signature);
    test.builder.calls.call_address(test.parameter(1), shade::signature_number{0}, {test.parameter(0), test.parameter(1)});
    EXPECT_EQ(bytecode_size::get_size(test.function()), 7);
}

TEST(bytecode_size, large_shuffle_counts_as_more) {
    built_function small({.parameters = {bytecode_type::i8x16}});
    small.builder.simd.shuffle(small.parameter(0), small.parameter(0), std::vector<uint8_t>(16));
    EXPECT_EQ(bytecode_size::get_size(small.function()), 3);

    built_function large({.parameters = {bytecode_type::i64x4}});
    large.builder.simd.shuffle(large.parameter(0), large.parameter(0), std::vector<uint8_t>(4));
    EXPECT_EQ(bytecode_size::get_size(large.function()), 6);

    //other instructions with the same type do not
    large.builder.simd.add(large.parameter(0), large.parameter(0));
    EXPECT_EQ(bytecode_size::get_size(large.function()), 9);
}

TEST(bytecode_size, all_functions_of_a_program) {
    built_function test;
    test.builder.block_ends.return_values();
    test.program.functions.push_back(test.function());

    //the return of each one, and 8 for each function itself
    EXPECT_EQ(bytecode_size::get_size_in_program(test.function()), 9);
    EXPECT_EQ(bytecode_size::get_size(test.program), 18);
}

TEST(bytecode_size, stack_slots) {
    built_function test;
    EXPECT_EQ(bytecode_size::get_stack_size(test.function()), 0);

    //each one with its alignment
    test.builder.add_slot(10, 8);
    test.builder.add_slot(0, 1);
    EXPECT_EQ(bytecode_size::get_stack_size(test.function()), 19);
}

TEST(bytecode_size, stack_slots_around_the_maximum) {
    constexpr size_t maximum = shade::limits::maximum_slots_size;

    built_function largest;
    largest.builder.add_slot(maximum - 8, 8);
    EXPECT_EQ(bytecode_size::get_stack_size(largest.function()), maximum);

    //the sum of these sizes does not fit in a number
    built_function too_large;
    too_large.builder.add_slot(std::numeric_limits<size_t>::max() / 2 + 1, 8);
    too_large.builder.add_slot(std::numeric_limits<size_t>::max() / 2 + 1, 8);
    EXPECT_GT(bytecode_size::get_stack_size(too_large.function()), maximum);
}
