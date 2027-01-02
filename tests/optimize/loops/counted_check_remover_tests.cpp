//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <cstddef>
#include <cstdint>
#include <functional>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/loops/counted_check_remover.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/opcode.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/loops/built_loop.hpp>

using shade::bytecode_type;
using shade::register_number;

namespace {
    struct checked_loop {
        uint64_t start = 0;
        uint64_t limit = 4;
        uint64_t length = 4;
        uint64_t step = 1;
        bytecode_type type = bytecode_type::i64;
        bool is_signed = true;
    };

    using index_calculation = std::function<register_number(shade::function_builder &, register_number)>;

    size_t count_checks_left(built_function &test) {
        EXPECT_EQ(test.find_error(), "");
        change_loops(test.function(), shade::counted_check_remover::run);
        EXPECT_EQ(test.find_error(), "");

        return count_instructions(test.function(), shade::opcode::check_bounds);
    }

    /// Whether the check of an index that is calculated from the counter stays.
    bool is_check_left(const checked_loop &loop, const index_calculation &get_index = [](shade::function_builder &, const register_number counter) { return counter; }) {
        built_function test;
        test.set_position();
        auto &builder = test.builder;
        const auto length = builder.constants.integer(bytecode_type::i64, loop.length);
        add_loop(builder, {.start = builder.constants.integer(loop.type, loop.start), .limit = builder.constants.integer(loop.type, loop.limit), .step = loop.step, .is_signed = loop.is_signed}, [&](const register_number counter) {
            builder.checks.check_bounds(get_index(builder, counter), length);
        });
        builder.block_ends.return_values();

        return count_checks_left(test) == 1;
    }

    /// The counter plus or minus a constant, and then extended.
    index_calculation with_distance(const uint64_t distance, const bool is_subtracted = false) {
        return [=](shade::function_builder &builder, const register_number counter) {
            const auto constant = builder.constants.integer(builder.get_type(counter), distance);
            const auto index = is_subtracted ? builder.integers.subtract(counter, constant) : builder.integers.add(counter, constant);

            return builder.get_type(counter) == bytecode_type::i64 ? index : builder.conversions.extend_signed(index, bytecode_type::i64);
        };
    }
}

TEST(counted_check_remover, constant_limit) {
    EXPECT_FALSE(is_check_left({.limit = 4, .length = 4}));
    EXPECT_TRUE(is_check_left({.limit = 5, .length = 4}));
    EXPECT_FALSE(is_check_left({.limit = 4, .length = 4, .is_signed = false}));
    EXPECT_TRUE(is_check_left({.limit = 5, .length = 4, .is_signed = false}));
    EXPECT_TRUE(is_check_left({.start = static_cast<uint64_t>(-1), .limit = 4, .length = 4}));
    EXPECT_FALSE(is_check_left({.limit = 9, .length = 9, .step = 4}));
}

TEST(counted_check_remover, distance_and_smaller_type) {
    for (const auto type : {bytecode_type::i8, bytecode_type::i32, bytecode_type::i64}) {
        EXPECT_FALSE(is_check_left({.limit = 3, .length = 4, .type = type}, with_distance(1)));
        EXPECT_TRUE(is_check_left({.limit = 4, .length = 4, .type = type}, with_distance(1)));
        EXPECT_FALSE(is_check_left({.start = 1, .limit = 5, .length = 4, .type = type}, with_distance(1, true)));
        EXPECT_TRUE(is_check_left({.start = 0, .limit = 5, .length = 4, .type = type}, with_distance(1, true)));
    }
}

TEST(counted_check_remover, extended_without_sign) {
    const auto extend = [](shade::function_builder &builder, const register_number counter) { return builder.conversions.extend_unsigned(counter, bytecode_type::i64); };
    EXPECT_FALSE(is_check_left({.type = bytecode_type::i32}, extend));
    //-1 becomes a very large number
    EXPECT_TRUE(is_check_left({.start = 0xFFFFFFFF, .type = bytecode_type::i32}, extend));
}

//126 + 2 does not fit in an i8, so the index becomes -128
TEST(counted_check_remover, distance_that_wraps_around) {
    EXPECT_TRUE(is_check_left({.limit = 127, .length = 1000, .type = bytecode_type::i8}, with_distance(2)));
    EXPECT_FALSE(is_check_left({.limit = 127, .length = 1000, .type = bytecode_type::i8}, with_distance(1)));
    EXPECT_TRUE(is_check_left({.start = 0xFF, .limit = 127, .length = 1000, .type = bytecode_type::i8}, with_distance(128, true)));
}

TEST(counted_check_remover, other_calculations_stay) {
    EXPECT_TRUE(is_check_left({}, [](shade::function_builder &builder, const register_number counter) { return builder.integers.multiply(counter, counter); }));
    EXPECT_TRUE(is_check_left({}, [](shade::function_builder &builder, const register_number counter) { return builder.integers.subtract(builder.constants.integer(bytecode_type::i64, 3), counter); }));
}

TEST(counted_check_remover, length_is_the_limit) {
    for (const uint64_t start : {uint64_t{0}, uint64_t{2}, static_cast<uint64_t>(-1)}) {
        built_function test({.parameters = {bytecode_type::i64, bytecode_type::i64}});
        test.set_position();
        add_loop(test.builder, {.start = test.builder.constants.integer(bytecode_type::i64, start), .limit = test.parameter(0)}, [&](const register_number counter) {
            test.builder.checks.check_bounds(counter, test.parameter(0));
            //another length says nothing
            test.builder.checks.check_bounds(counter, test.parameter(1));
        });
        test.builder.block_ends.return_values();

        EXPECT_EQ(count_checks_left(test), static_cast<int64_t>(start) < 0 ? 2 : 1);
    }
}

TEST(counted_check_remover, counter_of_a_loop_further_out) {
    built_function test;
    test.set_position();
    auto &builder = test.builder;
    const auto zero = builder.constants.integer(bytecode_type::i64, 0);
    const auto four = builder.constants.integer(bytecode_type::i64, 4);
    const auto five = builder.constants.integer(bytecode_type::i64, 5);
    add_loop(builder, {.start = zero, .limit = four}, [&](const register_number y) {
        add_loop(builder, {.start = zero, .limit = five}, [&](const register_number x) {
            builder.checks.check_bounds(y, four);
            builder.checks.check_bounds(x, five);
            builder.checks.check_bounds(x, four);
        });
    });
    builder.block_ends.return_values();

    EXPECT_EQ(count_checks_left(test), 1);
}

//after the last round, and in the first block, the counter can be equal to the limit
TEST(counted_check_remover, check_outside_the_rounds_stays) {
    built_function test;
    test.set_position();
    auto &builder = test.builder;
    const auto zero = builder.constants.integer(bytecode_type::i64, 0);
    const auto four = builder.constants.integer(bytecode_type::i64, 4);
    const auto counter = builder.add_block({bytecode_type::i64});
    const auto body = builder.add_block();
    const auto end = builder.add_block();
    const auto value = builder.get_parameter(counter, 0);
    builder.block_ends.jump(counter, {zero});
    builder.set_block(counter);
    builder.checks.check_bounds(value, four);
    builder.block_ends.branch(builder.comparisons.less_signed(value, four), {body}, {end});
    builder.set_block(body);
    builder.block_ends.jump(counter, {builder.integers.add(value, builder.constants.integer(bytecode_type::i64, 1))});
    builder.set_block(end);
    builder.checks.check_bounds(value, four);
    builder.block_ends.return_values();

    EXPECT_EQ(count_checks_left(test), 2);
}
