//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/loops/loop_check_mover.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/opcode.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/loops/built_loop.hpp>
#include <tests/optimize/optimized_function.hpp>

using shade::bytecode_type;
using shade::opcode;
using shade::register_number;

namespace {
    void expect_moved_checks(built_function &test, const std::string_view text) {
        expect_optimized(test.program, [](shade::bytecode_function &function) { change_loops(function, shade::loop_check_mover::run); }, text);
    }

    /// Whether the loop still has a `check_null` of the first parameter, which is the last thing that `add_code` adds to each round.
    bool is_check_left(const uint64_t round_count, const std::function<void(built_function &, register_number)> &add_code) {
        built_function test({.parameters = {bytecode_type::address, bytecode_type::i64}});
        test.set_position();
        auto &constants = test.builder.constants;
        add_loop(test.builder, {.start = constants.integer(bytecode_type::i64, 0), .limit = constants.integer(bytecode_type::i64, round_count)}, [&](const register_number counter) { add_code(test, counter); });
        test.builder.block_ends.return_values();
        EXPECT_EQ(test.find_error(), "");
        change_loops(test.function(), shade::loop_check_mover::run);
        EXPECT_EQ(test.find_error(), "");
        EXPECT_EQ(count_instructions(test.function(), opcode::check_null), 1);

        return std::ranges::contains(test.function().blocks[2].instructions, opcode::check_null, &shade::instruction::operation);
    }
}

TEST(loop_check_mover, check_in_the_first_block) {
    built_function test({.parameters = {bytecode_type::address, bytecode_type::i64}});
    test.set_position();
    auto &builder = test.builder;
    add_loop(builder, {.start = test.parameter(1), .limit = test.parameter(1), .add_first_code = [&] { builder.checks.check_null(test.parameter(0)); }}, [](register_number) {});
    builder.block_ends.return_values();

    expect_moved_checks(test, R"(

  block 0 (%0: address, %1: i64):
    check_null %0 at 0:12
    jump block 1(%1)

  block 1 (%2: i64):
    %3 = less_signed i64 %2, %1
    branch %3, block 2, block 3

  block 2:
    %4 = constant i64 1
    %5 = add i64 %2, %4
    jump block 1(%5)

  block 3:
    return
)");
}

TEST(loop_check_mover, check_with_a_constant_of_the_loop) {
    built_function test({.parameters = {bytecode_type::i64}});
    test.set_position();
    auto &builder = test.builder;
    add_loop(builder, {.start = test.parameter(0), .limit = test.parameter(0), .add_first_code = [&] { builder.checks.check_bounds(builder.constants.integer(bytecode_type::i64, 5), test.parameter(0)); }}, [](register_number) {});
    builder.block_ends.return_values();

    expect_moved_checks(test, R"(

  block 0 (%0: i64):
    %1 = constant i64 5
    check_bounds %1, %0 at 0:12
    jump block 1(%0)

  block 1 (%2: i64):
    %3 = less_signed i64 %2, %0
    branch %3, block 2, block 3

  block 2:
    %4 = constant i64 1
    %5 = add i64 %2, %4
    jump block 1(%5)

  block 3:
    return
)");
}

TEST(loop_check_mover, check_in_a_round_that_certainly_runs) {
    const auto add_check = [](built_function &test, register_number) { test.builder.checks.check_null(test.parameter(0)); };
    EXPECT_FALSE(is_check_left(1, add_check));
    EXPECT_TRUE(is_check_left(0, add_check));
}

TEST(loop_check_mover, check_after_something_that_a_program_can_notice) {
    EXPECT_TRUE(is_check_left(4, [](built_function &test, const register_number counter) {
        test.builder.memory.store(test.parameter(0), counter);
        test.builder.checks.check_null(test.parameter(0));
    }));
    //this check can fail in the second round, and is then the first error
    EXPECT_TRUE(is_check_left(4, [](built_function &test, const register_number counter) {
        test.builder.checks.check_bounds(counter, test.parameter(1));
        test.builder.checks.check_null(test.parameter(0));
    }));
    EXPECT_TRUE(is_check_left(4, [](built_function &test, register_number) {
        test.builder.calls.call(shade::function_number{0}, {test.parameter(0), test.parameter(1)});
        test.builder.checks.check_null(test.parameter(0));
    }));
    //nobody can notice these
    EXPECT_FALSE(is_check_left(4, [](built_function &test, const register_number counter) {
        test.builder.integers.add(counter, test.builder.memory.load(bytecode_type::i64, test.parameter(0)));
        test.builder.checks.check_bounds(test.parameter(1), test.parameter(1));
        test.builder.checks.check_null(test.parameter(0));
    }));
}

TEST(loop_check_mover, check_of_a_value_of_the_loop) {
    EXPECT_TRUE(is_check_left(4, [](built_function &test, register_number) {
        test.builder.checks.check_null(test.builder.memory.load(bytecode_type::address, test.parameter(0)));
    }));
}

TEST(loop_check_mover, check_moves_out_of_two_loops) {
    built_function test({.parameters = {bytecode_type::address}});
    test.set_position();
    auto &builder = test.builder;
    const loop_header header = {.start = builder.constants.integer(bytecode_type::i64, 0), .limit = builder.constants.integer(bytecode_type::i64, 4)};
    add_loop(builder, header, [&](register_number) {
        add_loop(builder, header, [&](register_number) { builder.checks.check_null(test.parameter(0)); });
    });
    builder.block_ends.return_values();
    change_loops(test.function(), shade::loop_check_mover::run);

    EXPECT_EQ(test.find_error(), "");
    EXPECT_TRUE(std::ranges::contains(test.function().blocks[0].instructions, opcode::check_null, &shade::instruction::operation));
}
