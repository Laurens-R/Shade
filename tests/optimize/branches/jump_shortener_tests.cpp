//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/branches/jump_shortener.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/limits.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/optimized_function.hpp>

using shade::bytecode_type;

namespace {
    void shorten(shade::bytecode_function &function) {
        shade::jump_shortener::run(function, shade::limits::maximum_function_size);
    }

    /// `return a && b ? 1 : 2`, in which the block that joins the two values passes a constant itself.
    struct condition_with_and {
        built_function test{{.parameters = {bytecode_type::boolean, bytecode_type::boolean}, .results = {bytecode_type::i32}}};

        condition_with_and() {
            auto &builder = test.builder;
            const auto right = builder.add_block();
            const auto joined = builder.add_block({bytecode_type::boolean});
            const auto end = builder.add_block({bytecode_type::i32});
            const auto is_false = builder.constants.boolean(false);
            builder.block_ends.branch(test.parameter(0), {.block = right, .arguments = {}}, {.block = joined, .arguments = {is_false}});

            builder.set_block(right);
            builder.block_ends.jump(joined, {test.parameter(1)});

            builder.set_block(joined);
            const auto one = builder.constants.integer(bytecode_type::i32, 1);
            const auto two = builder.constants.integer(bytecode_type::i32, 2);
            builder.block_ends.branch(builder.get_parameter(joined, 0), {.block = end, .arguments = {one}}, {.block = end, .arguments = {two}});

            builder.set_block(end);
            builder.block_ends.return_values({builder.get_parameter(end, 0)});
        }
    };
}

TEST(jump_shortener, constant_of_a_condition) {
    condition_with_and condition;

    expect_optimized(condition.test.program, shorten, R"(

  block 0 (%0: bool, %1: bool):
    %2 = constant i32 1
    %3 = constant i32 2
    %4 = constant bool false
    branch %0, block 1, block 3(%3)

  block 1:
    jump block 2(%1)

  block 2 (%5: bool):
    branch %5, block 3(%2), block 3(%3)

  block 3 (%6: i32):
    return %6
)");
}

TEST(jump_shortener, parameter_of_the_skipped_block_is_passed_on) {
    built_function test({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}});
    auto &builder = test.builder;
    const auto skipped = builder.add_block({bytecode_type::boolean, bytecode_type::i32});
    const auto first = builder.add_block({bytecode_type::i32});
    const auto second = builder.add_block();
    builder.block_ends.jump(skipped, {builder.constants.boolean(true), test.parameter(0)});
    builder.set_block(skipped);
    builder.block_ends.branch(builder.get_parameter(skipped, 0), {.block = first, .arguments = {builder.get_parameter(skipped, 1)}}, {.block = second, .arguments = {}});
    builder.set_block(first);
    builder.block_ends.return_values({builder.get_parameter(first, 0)});
    builder.set_block(second);
    builder.block_ends.return_values({test.parameter(0)});

    shorten(test.function());
    EXPECT_EQ(test.find_error(), "");
    builder.set_block(shade::block_number{0});
    EXPECT_EQ(test.print_last(), "jump block 2(%0)");
}

//block 2 uses the parameter of block 1, so it only has a value if block 1 has run
TEST(jump_shortener, block_of_which_a_parameter_is_used_later_stays) {
    built_function test({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}});
    auto &builder = test.builder;
    const auto condition = builder.add_block({bytecode_type::boolean, bytecode_type::i32});
    const auto next = builder.add_block();
    builder.block_ends.jump(condition, {builder.constants.boolean(true), test.parameter(0)});
    builder.set_block(condition);
    builder.block_ends.branch(builder.get_parameter(condition, 0), {.block = next, .arguments = {}}, {.block = next, .arguments = {}});
    builder.set_block(next);
    builder.block_ends.return_values({builder.get_parameter(condition, 1)});

    shorten(test.function());
    EXPECT_EQ(test.find_error(), "");
    builder.set_block(shade::block_number{0});
    EXPECT_EQ(test.print_last(), "jump block 1(%3, %0)");
}

TEST(jump_shortener, block_with_other_instructions_stays) {
    built_function test({.parameters = {bytecode_type::address}});
    auto &builder = test.builder;
    test.set_position();
    const auto condition = builder.add_block({bytecode_type::boolean});
    const auto next = builder.add_block();
    builder.block_ends.jump(condition, {builder.constants.boolean(true)});
    builder.set_block(condition);
    builder.checks.check_null(test.parameter(0));
    builder.block_ends.branch(builder.get_parameter(condition, 0), {.block = next, .arguments = {}}, {.block = next, .arguments = {}});
    builder.set_block(next);
    builder.block_ends.return_values();

    shorten(test.function());
    EXPECT_EQ(test.find_error(), "");
    builder.set_block(shade::block_number{0});
    EXPECT_EQ(test.print_last(), "jump block 1(%2)");
}

TEST(jump_shortener, loop_without_an_end) {
    built_function test;
    auto &builder = test.builder;
    const auto loop = builder.add_block({bytecode_type::boolean});
    const auto end = builder.add_block();
    const auto is_true = builder.constants.boolean(true);
    builder.block_ends.jump(loop, {is_true});
    builder.set_block(loop);
    builder.block_ends.branch(builder.get_parameter(loop, 0), {.block = loop, .arguments = {is_true}}, {.block = end, .arguments = {}});
    builder.set_block(end);
    builder.block_ends.return_values();

    shorten(test.function());
    EXPECT_EQ(test.find_error(), "");
    builder.set_block(shade::block_number{0});
    EXPECT_EQ(test.print_last(), "jump block 1(%1)");
}

TEST(jump_shortener, function_without_room_stays) {
    condition_with_and condition;
    shade::jump_shortener::run(condition.test.function(), 0);
    condition.test.builder.set_block(shade::block_number{0});

    EXPECT_EQ(condition.test.print_last(), "branch %0, block 1, block 2(%4)");
}
