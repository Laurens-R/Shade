//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <array>
#include <cstddef>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_size.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/simd_usage.hpp>
#include <shared/limits.hpp>

#include "built_function.hpp"

using shade::bytecode_type;
using shade::register_number;
using shade::simd_usage;

namespace {
    /// The size for a function without mistakes. Without stack slots, it is also what the limits use.
    size_t get_stack_size(built_function &test) {
        EXPECT_EQ(test.find_error(), "");
        const size_t size = simd_usage::get_stack_size(test.function());
        EXPECT_EQ(shade::bytecode_size::get_stack_size(test.function()), size);

        return size;
    }

    register_number load(built_function &test, const bytecode_type type) {
        return test.builder.memory.load(type, test.parameter(0));
    }

    void store(built_function &test, const register_number value) {
        test.builder.memory.store(test.parameter(0), value);
    }
}

TEST(simd_usage, program_with_and_without_simd) {
    built_function without({.parameters = {bytecode_type::f64, bytecode_type::address}});
    without.builder.block_ends.return_values();
    EXPECT_FALSE(simd_usage::uses_simd(without.program));
    EXPECT_EQ(get_stack_size(without), 0);

    //only the second function uses it
    built_function with({.parameters = {bytecode_type::address}});
    (void) load(with, bytecode_type::f32x4);
    with.builder.block_ends.return_values();
    EXPECT_FALSE(simd_usage::uses_simd(without.function()));
    EXPECT_TRUE(simd_usage::uses_simd(with.function()));
    without.program.functions.push_back(with.function());
    EXPECT_TRUE(simd_usage::uses_simd(without.program));
}

TEST(simd_usage, values_at_the_same_time_in_a_block) {
    built_function test({.parameters = {bytecode_type::address}});

    //at most two at the same time, however often it is repeated
    for (size_t index = 0; index < 10; ++index) {
        const auto value = load(test, bytecode_type::i32x4);
        store(test, test.builder.simd.add(value, value));
    }

    //a value without a use still needs a place
    (void) load(test, bytecode_type::f64x2);
    test.builder.block_ends.return_values();
    EXPECT_EQ(get_stack_size(test), 2 * 16);
}

TEST(simd_usage, both_operands_and_the_result) {
    built_function test({.parameters = {bytecode_type::address}});
    const auto first = load(test, bytecode_type::i32x8);
    const auto second = load(test, bytecode_type::i32x8);
    const auto third = load(test, bytecode_type::i32x8);
    const auto sum = test.builder.simd.add(first, second);
    store(test, test.builder.simd.add(sum, third));
    test.builder.block_ends.return_values();
    EXPECT_EQ(get_stack_size(test), 4 * 32);
}

TEST(simd_usage, sizes_do_not_share_their_registers) {
    built_function test({.parameters = {bytecode_type::address}});
    store(test, load(test, bytecode_type::i8x16));
    store(test, load(test, bytecode_type::i8x32));
    test.builder.block_ends.return_values();
    EXPECT_EQ(get_stack_size(test), 16 + 32);
}

TEST(simd_usage, values_in_more_than_one_block) {
    built_function test({.parameters = {bytecode_type::address}});
    const auto next = test.builder.add_block({bytecode_type::f32x8});
    const auto first = load(test, bytecode_type::f32x4);
    const auto argument = load(test, bytecode_type::f32x8);
    test.builder.block_ends.jump(next, {argument});
    test.builder.set_block(next);
    const auto second = load(test, bytecode_type::f32x4);
    store(test, second);
    store(test, first);
    store(test, test.builder.get_parameter(next, 0));
    test.builder.block_ends.return_values();

    //`first` and the parameter always have a place, next to the largest number in one block: `argument`, and `second`
    EXPECT_EQ(get_stack_size(test), 16 + 32 + 32 + 16);
}

TEST(simd_usage, together_with_slots) {
    built_function test({.parameters = {bytecode_type::address}});
    test.builder.add_slot(10, 8);
    store(test, load(test, bytecode_type::i8x16));
    test.builder.block_ends.return_values();
    EXPECT_EQ(shade::bytecode_size::get_stack_size(test.function()), 18 + 16);

    test.builder.add_slot(shade::limits::maximum_slots_size - 18 - 1 - 15, 1);
    EXPECT_GT(shade::bytecode_size::get_stack_size(test.function()), shade::limits::maximum_slots_size);
}
