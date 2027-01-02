//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/loops/round_joiner.hpp>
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

    bool join(shade::bytecode_function &function, const size_t room = enough_room) {
        const shade::loop_structure loops(function, enough_room);
        const shade::counted_loops counted(function, loops);

        return shade::round_joiner::run(function, loops, counted, room);
    }

    /// Whether the rounds of this loop are joined. It gets an `address`, two `i64` and a `bool`.
    bool is_joined(const std::function<void(built_function &, register_number)> &add_round, const uint64_t step = 1) {
        built_function test({.parameters = {bytecode_type::address, bytecode_type::i64, bytecode_type::i64, bytecode_type::boolean}});
        test.set_position();
        add_loop(test.builder, {.start = test.parameter(1), .limit = test.parameter(2), .step = step}, [&](const register_number counter) { add_round(test, counter); });
        test.builder.block_ends.return_values();
        EXPECT_EQ(test.find_error(), "");
        const bool is_changed = join(test.function());
        EXPECT_EQ(test.find_error(), "");

        return is_changed;
    }

    bool is_constant_loop_joined(const uint64_t round_count, const size_t room = enough_room) {
        built_function test({.parameters = {bytecode_type::address}});
        auto &constants = test.builder.constants;
        add_loop(test.builder, {.start = constants.integer(bytecode_type::i64, 0), .limit = constants.integer(bytecode_type::i64, round_count)}, [&](const register_number counter) { test.builder.memory.store(test.parameter(0), counter); });
        test.builder.block_ends.return_values();
        const bool is_changed = join(test.function(), room);
        EXPECT_EQ(test.find_error(), "");

        return is_changed;
    }

    void add_store(built_function &test, const register_number counter) {
        test.builder.memory.store(test.parameter(0), counter);
    }
}

TEST(round_joiner, unknown_number_of_rounds) {
    built_function test({.parameters = {bytecode_type::address, bytecode_type::i64, bytecode_type::i64}});
    add_loop(test.builder, {.start = test.parameter(1), .limit = test.parameter(2)}, [&](const register_number counter) { add_store(test, counter); });
    test.builder.block_ends.return_values();

    expect_optimized(test.program, [](shade::bytecode_function &function) { EXPECT_TRUE(join(function)); }, R"(

  block 0 (%0: address, %1: i64, %2: i64):
    %3 = less_signed i64 %1, %2
    branch %3, block 1, block 11(%1)

  block 1:
    %4 = constant i64 3
    %5 = subtract i64 %2, %4
    %6 = subtract i64 %2, %1
    %7 = less_unsigned i64 %4, %6
    branch %7, block 2(%1), block 11(%1)

  block 2 (%8: i64):
    %9 = less_signed i64 %8, %5
    branch %9, block 3, block 11(%8)

  block 3:
    %10 = less_signed i64 %8, %2
    jump block 4

  block 4:
    store i64 %0, 0, %8
    %11 = constant i64 1
    %12 = add i64 %8, %11
    jump block 5

  block 5:
    %13 = less_signed i64 %12, %2
    jump block 6

  block 6:
    store i64 %0, 0, %12
    %14 = constant i64 1
    %15 = add i64 %12, %14
    jump block 7

  block 7:
    %16 = less_signed i64 %15, %2
    jump block 8

  block 8:
    store i64 %0, 0, %15
    %17 = constant i64 1
    %18 = add i64 %15, %17
    jump block 9

  block 9:
    %19 = less_signed i64 %18, %2
    jump block 10

  block 10:
    store i64 %0, 0, %18
    %20 = constant i64 1
    %21 = add i64 %18, %20
    jump block 2(%21)

  block 11 (%22: i64):
    %23 = less_signed i64 %22, %2
    branch %23, block 12, block 13

  block 12:
    store i64 %0, 0, %22
    %24 = constant i64 1
    %25 = add i64 %22, %24
    jump block 11(%25)

  block 13:
    return
)");
}

TEST(round_joiner, known_number_of_rounds) {
    EXPECT_TRUE(is_constant_loop_joined(100));
    EXPECT_TRUE(is_constant_loop_joined(shade::limits::joined_round_count));
    EXPECT_FALSE(is_constant_loop_joined(shade::limits::joined_round_count - 1));
}

TEST(round_joiner, room_in_the_function) {
    //a round is 14, and the conditions need at most 36
    EXPECT_TRUE(is_constant_loop_joined(100, 92));
    EXPECT_FALSE(is_constant_loop_joined(100, 91));
}

TEST(round_joiner, loops_that_stay) {
    EXPECT_TRUE(is_joined(add_store));
    //too large
    EXPECT_FALSE(is_joined([](built_function &test, const register_number counter) {
        for (size_t count = 0; count < shade::limits::maximum_joined_round_size / 3; ++count) {
            add_store(test, counter);
        }
    }));
    EXPECT_FALSE(is_joined([](built_function &test, register_number) { test.builder.calls.call(shade::function_number{0}, {test.parameter(0), test.parameter(1), test.parameter(2), test.parameter(3)}); }));
    //a `break`
    EXPECT_FALSE(is_joined([](built_function &test, register_number) {
        const auto next = test.builder.add_block();
        test.builder.block_ends.branch(test.parameter(3), {shade::block_number{3}}, {next});
        test.builder.set_block(next);
    }));
    //with a step of more than 1, it is not certain that the counter does not wrap around
    EXPECT_FALSE(is_joined(add_store, 2));
}

TEST(round_joiner, only_the_inner_loop) {
    built_function test({.parameters = {bytecode_type::address, bytecode_type::i64}});
    auto &builder = test.builder;
    const auto zero = builder.constants.integer(bytecode_type::i64, 0);
    add_loop(builder, {.start = zero, .limit = test.parameter(1)}, [&](register_number) {
        add_loop(builder, {.start = zero, .limit = test.parameter(1)}, [&](const register_number counter) { add_store(test, counter); });
    });
    builder.block_ends.return_values();

    EXPECT_TRUE(join(test.function()));
    EXPECT_EQ(test.find_error(), "");
    EXPECT_EQ(count_instructions(test.function(), opcode::store), 1 + shade::limits::joined_round_count);
}
