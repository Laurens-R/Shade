//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/function_rewriter.hpp>
#include <compiler/frontend/optimize/loops/loop_unroller.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/opcode.hpp>
#include <shared/limits.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/loops/built_loop.hpp>
#include <tests/optimize/optimized_function.hpp>

using shade::bytecode_type;
using shade::opcode;
using shade::register_number;

namespace {
    constexpr size_t enough_room = std::numeric_limits<size_t>::max();

    bool unroll(shade::bytecode_function &function, const size_t room = enough_room) {
        const shade::loop_structure loops(function, enough_room);
        const shade::counted_loops counted(function, loops);

        const bool is_changed = shade::loop_unroller::run(function, loops, counted, room);
        shade::function_rewriter::renumber(function);

        return is_changed;
    }

    /// Adds a loop with this number of rounds, and returns afterwards.
    void add_rounds(built_function &test, const uint64_t count, const std::function<void(register_number)> &add_round) {
        auto &constants = test.builder.constants;
        add_loop(test.builder, {.start = constants.integer(bytecode_type::i64, 0), .limit = constants.integer(bytecode_type::i64, count)}, add_round);
        test.builder.block_ends.return_values();
        ASSERT_EQ(test.find_error(), "");
    }

    /// The number of stores after a loop with one in each round was replaced, or nothing if it stays.
    size_t count_stores(const uint64_t round_count, const size_t room = enough_room) {
        built_function test({.parameters = {bytecode_type::address}});
        add_rounds(test, round_count, [&](const register_number counter) { test.builder.memory.store(test.parameter(0), counter); });
        const bool is_changed = unroll(test.function(), room);
        EXPECT_EQ(test.find_error(), "");
        EXPECT_EQ(shade::loop_structure::can_have_loops(test.function()), !is_changed);

        return count_instructions(test.function(), opcode::store);
    }
}

TEST(loop_unroller, rounds_and_what_comes_after) {
    built_function test({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}});
    auto &builder = test.builder;
    const auto first = builder.add_block({bytecode_type::i32, bytecode_type::i32});
    const auto body = builder.add_block();
    const auto end = builder.add_block();
    builder.block_ends.jump(first, {test.parameter(0), builder.constants.integer(bytecode_type::i32, 1)});
    builder.set_block(first);
    builder.block_ends.branch(builder.comparisons.less_signed(builder.get_parameter(first, 1), builder.constants.integer(bytecode_type::i32, 5)), {body}, {end});
    builder.set_block(body);
    builder.block_ends.jump(first, {builder.integers.multiply(builder.get_parameter(first, 0), builder.get_parameter(first, 1)), builder.integers.add(builder.get_parameter(first, 1), builder.constants.integer(bytecode_type::i32, 2))});
    builder.set_block(end);
    builder.block_ends.return_values({builder.integers.add(builder.get_parameter(first, 0), builder.get_parameter(first, 1))});

    expect_optimized(test.program, [](shade::bytecode_function &function) { EXPECT_TRUE(unroll(function)); }, R"(

  block 0 (%0: i32):
    %1 = constant i32 1
    jump block 1

  block 1:
    %2 = constant i32 1
    %3 = constant i32 5
    %4 = less_signed i32 %2, %3
    jump block 2

  block 2:
    %5 = multiply i32 %0, %2
    %6 = constant i32 2
    %7 = add i32 %2, %6
    jump block 3

  block 3:
    %8 = constant i32 3
    %9 = constant i32 5
    %10 = less_signed i32 %8, %9
    jump block 4

  block 4:
    %11 = multiply i32 %5, %8
    %12 = constant i32 2
    %13 = add i32 %8, %12
    jump block 5(%11, %13)

  block 5 (%14: i32, %15: i32):
    %16 = constant i32 5
    %17 = less_signed i32 %15, %16
    jump block 6

  block 6:
    %18 = add i32 %14, %15
    return %18
)");
}

TEST(loop_unroller, number_of_rounds) {
    constexpr auto maximum = shade::limits::maximum_unrolled_rounds;
    EXPECT_EQ(count_stores(0), 0);
    EXPECT_EQ(count_stores(1), 1);
    EXPECT_EQ(count_stores(maximum), maximum);
    //the loop stays
    EXPECT_EQ(count_stores(maximum + 1), 1);
}

TEST(loop_unroller, room_in_the_function) {
    //the first block has 1 + 2 + 2, and the other one 3 + 1 + 3 + 2, with the counter that is added
    constexpr size_t round_size = 15;
    EXPECT_EQ(count_stores(2, 2 * round_size), 2);
    EXPECT_EQ(count_stores(2, 2 * round_size - 1), 1);
}

TEST(loop_unroller, size_of_all_rounds) {
    for (const bool is_too_large : {false, true}) {
        built_function test({.parameters = {bytecode_type::address}});
        add_rounds(test, 2, [&](const register_number counter) {
            //a store counts as 3
            for (size_t count = 0; count < (shade::limits::maximum_unrolled_size / 2 - 12) / 3 + (is_too_large ? 1 : 0); ++count) {
                test.builder.memory.store(test.parameter(0), counter);
            }
        });

        EXPECT_EQ(unroll(test.function()), !is_too_large);
        EXPECT_EQ(test.find_error(), "");
    }
}

TEST(loop_unroller, unknown_limit) {
    built_function test({.parameters = {bytecode_type::i64, bytecode_type::i64}});
    add_loop(test.builder, {.start = test.parameter(0), .limit = test.parameter(1)}, [](register_number) {});
    test.builder.block_ends.return_values();

    EXPECT_FALSE(unroll(test.function()));
}

TEST(loop_unroller, loop_with_another_way_out) {
    for (const bool returns : {false, true}) {
        built_function test({.parameters = {bytecode_type::boolean, bytecode_type::address}});
        auto &builder = test.builder;
        shade::block_number out{};
        add_rounds(test, 3, [&](const register_number counter) {
            out = builder.add_block();
            const auto next = builder.add_block();
            builder.block_ends.branch(test.parameter(0), {out}, {next});
            builder.set_block(out);

            if (returns) {
                builder.memory.store(test.parameter(1), counter);
                builder.block_ends.return_values();
            } else {
                //the block after the loop
                builder.block_ends.jump(shade::block_number{3});
            }

            builder.set_block(next);
        });

        EXPECT_EQ(unroll(test.function()), returns);
        EXPECT_EQ(test.find_error(), "");
        EXPECT_EQ(count_instructions(test.function(), opcode::store), returns ? 3 : 0);
    }
}

TEST(loop_unroller, loops_inside_each_other) {
    built_function test({.parameters = {bytecode_type::address}});
    auto &builder = test.builder;
    add_rounds(test, 2, [&](const register_number outer) {
        add_loop(builder, {.start = builder.constants.integer(bytecode_type::i64, 0), .limit = builder.constants.integer(bytecode_type::i64, 3)}, [&](const register_number inner) {
            builder.memory.store(builder.constants.element_address(test.parameter(0), outer, 8), inner);
        });
    });
    unroll(test.function());

    EXPECT_EQ(test.find_error(), "");
    //all six are larger than `maximum_unrolled_size` allows, so the outer loop stays
    EXPECT_EQ(count_instructions(test.function(), opcode::store), 3);
}

TEST(loop_unroller, inner_loop_with_an_unknown_limit) {
    built_function test({.parameters = {bytecode_type::address, bytecode_type::i64}});
    auto &builder = test.builder;
    add_rounds(test, 2, [&](const register_number outer) {
        add_loop(builder, {.start = outer, .limit = test.parameter(1)}, [&](const register_number inner) { builder.memory.store(test.parameter(0), inner); });
    });

    EXPECT_TRUE(unroll(test.function()));
    EXPECT_EQ(test.find_error(), "");
    EXPECT_EQ(count_instructions(test.function(), opcode::store), 2);
    EXPECT_EQ(shade::loop_structure(test.function(), 0).get_loops().size(), 2);
}

//the loop on the path to the `return` is a part of the round of the other one
TEST(loop_unroller, loop_before_a_return) {
    built_function test({.parameters = {bytecode_type::boolean, bytecode_type::address}});
    auto &builder = test.builder;
    add_rounds(test, 2, [&](register_number) {
        const auto out = builder.add_block();
        const auto next = builder.add_block();
        builder.block_ends.branch(test.parameter(0), {out}, {next});
        builder.set_block(out);
        add_loop(builder, {.start = builder.constants.integer(bytecode_type::i64, 0), .limit = builder.constants.integer(bytecode_type::i64, 2)}, [&](const register_number counter) { builder.memory.store(test.parameter(1), counter); });
        builder.block_ends.return_values();
        builder.set_block(next);
    });

    EXPECT_TRUE(unroll(test.function()));
    EXPECT_EQ(test.find_error(), "");
}
