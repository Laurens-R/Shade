//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <cstdint>
#include <limits>
#include <optional>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/loops/counted_loops.hpp>
#include <compiler/frontend/optimize/loops/loop_structure.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/loops/built_loop.hpp>

using shade::bytecode_type;
using shade::counted_loop;

namespace {
    /// What is known about the only loop of the function.
    std::optional<counted_loop> find_only_loop(built_function &test) {
        EXPECT_EQ(test.find_error(), "");
        const shade::loop_structure loops(test.function(), std::numeric_limits<size_t>::max());
        const shade::counted_loops counted(test.function(), loops);
        const auto *const loop = counted.get(0);

        return loop == nullptr ? std::nullopt : std::optional(*loop);
    }

    struct constant_loop {
        uint64_t start = 0;
        uint64_t limit = 0;
        uint64_t step = 1;
        bytecode_type type = bytecode_type::i32;
        bool is_signed = true;
    };

    std::optional<counted_loop> find_constant_loop(const constant_loop &loop) {
        built_function test;
        auto &constants = test.builder.constants;
        add_loop(test.builder, {.start = constants.integer(loop.type, loop.start), .limit = constants.integer(loop.type, loop.limit), .step = loop.step, .is_signed = loop.is_signed}, [](shade::register_number) {});
        test.builder.block_ends.return_values();

        return find_only_loop(test);
    }

    std::optional<uint64_t> count_rounds(const constant_loop &loop) {
        const auto found = find_constant_loop(loop);

        return found ? found->get_round_count() : std::nullopt;
    }
}

TEST(counted_loops, number_of_rounds) {
    EXPECT_EQ(count_rounds({.start = 0, .limit = 10}), 10);
    EXPECT_EQ(count_rounds({.start = 3, .limit = 10, .step = 3}), 3);
    EXPECT_EQ(count_rounds({.start = 3, .limit = 9, .step = 3}), 2);
    EXPECT_EQ(count_rounds({.start = 10, .limit = 10}), 0);
    EXPECT_EQ(count_rounds({.start = 11, .limit = 10}), 0);
    //-5 up to 5
    EXPECT_EQ(count_rounds({.start = 0xFFFFFFFB, .limit = 5}), 10);
    EXPECT_EQ(count_rounds({.start = 0xFFFFFFFB, .limit = 5, .is_signed = false}), 0);
}

TEST(counted_loops, counter_that_would_wrap_around) {
    //100 + 27 is the largest i8
    EXPECT_TRUE(find_constant_loop({.start = 0, .limit = 126, .step = 127, .type = bytecode_type::i8}));
    EXPECT_FALSE(find_constant_loop({.start = 100, .limit = 126, .step = 28, .type = bytecode_type::i8}));
    EXPECT_TRUE(find_constant_loop({.start = 100, .limit = 126, .step = 27, .type = bytecode_type::i8}));
    EXPECT_TRUE(find_constant_loop({.start = 0, .limit = 127, .type = bytecode_type::i8}));
    EXPECT_FALSE(find_constant_loop({.start = 0, .limit = std::numeric_limits<int64_t>::max(), .step = 2, .type = bytecode_type::i64}));
}

TEST(counted_loops, unknown_start_and_limit) {
    for (const uint64_t step : {1, 2}) {
        built_function test({.parameters = {bytecode_type::i64, bytecode_type::i64}});
        add_loop(test.builder, {.start = test.parameter(0), .limit = test.parameter(1), .step = step}, [](shade::register_number) {});
        test.builder.block_ends.return_values();
        const auto loop = find_only_loop(test);

        //with a larger step, the counter could pass the limit and wrap around
        ASSERT_EQ(loop.has_value(), step == 1);

        if (loop) {
            EXPECT_EQ(loop->start, test.parameter(0));
            EXPECT_EQ(loop->limit, test.parameter(1));
            EXPECT_FALSE(loop->get_round_count());
        }
    }
}

TEST(counted_loops, limit_that_changes) {
    built_function test({.parameters = {bytecode_type::address, bytecode_type::i64}});
    auto &builder = test.builder;
    const auto first = builder.add_block({bytecode_type::i64});
    const auto body = builder.add_block();
    const auto end = builder.add_block();
    const auto counter = builder.get_parameter(first, 0);
    builder.block_ends.jump(first, {test.parameter(1)});
    builder.set_block(first);
    builder.block_ends.branch(builder.comparisons.less_signed(counter, builder.memory.load(bytecode_type::i64, test.parameter(0))), {body}, {end});
    builder.set_block(body);
    builder.block_ends.jump(first, {builder.integers.add(counter, builder.constants.integer(bytecode_type::i64, 1))});
    builder.set_block(end);
    builder.block_ends.return_values();

    EXPECT_FALSE(find_only_loop(test));
}

TEST(counted_loops, counter_that_goes_down_or_stays) {
    EXPECT_FALSE(find_constant_loop({.start = 0, .limit = 10, .step = 0}));
    EXPECT_FALSE(find_constant_loop({.start = 0, .limit = 10, .step = 0xFFFFFFFF}));
}

TEST(counted_loops, two_blocks_that_go_back) {
    built_function test({.parameters = {bytecode_type::i32, bytecode_type::boolean}});
    auto &builder = test.builder;
    add_loop(builder, {.start = test.parameter(0), .limit = test.parameter(0)}, [&](const shade::register_number counter) {
        const auto left = builder.add_block();
        const auto right = builder.add_block();
        const auto next = builder.integers.add(counter, builder.constants.integer(bytecode_type::i32, 1));
        builder.block_ends.branch(test.parameter(1), {left}, {right});
        builder.set_block(left);
        builder.block_ends.jump(shade::block_number{1}, {next});
        builder.set_block(right);
        builder.block_ends.jump(shade::block_number{1}, {next});
    });
    builder.block_ends.return_values();

    EXPECT_FALSE(find_only_loop(test));
}

TEST(counted_loops, condition_that_continues_if_it_is_false) {
    built_function test({.parameters = {bytecode_type::i32}});
    auto &builder = test.builder;
    const auto first = builder.add_block({bytecode_type::i32});
    const auto body = builder.add_block();
    const auto end = builder.add_block();
    const auto counter = builder.get_parameter(first, 0);
    builder.block_ends.jump(first, {test.parameter(0)});
    builder.set_block(first);
    builder.block_ends.branch(builder.comparisons.less_signed(counter, test.parameter(0)), {end}, {body});
    builder.set_block(body);
    builder.block_ends.jump(first, {builder.integers.add(counter, builder.constants.integer(bytecode_type::i32, 1))});
    builder.set_block(end);
    builder.block_ends.return_values();

    EXPECT_FALSE(find_only_loop(test));
}
