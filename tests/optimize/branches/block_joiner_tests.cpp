//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/branches/block_joiner.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/optimized_function.hpp>

using shade::block_joiner;
using shade::bytecode_type;

//the blocks are not in the order in which they run
TEST(block_joiner, several_blocks) {
    built_function test({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}});
    auto &builder = test.builder;
    const auto last = builder.add_block({bytecode_type::i32});
    const auto middle = builder.add_block({bytecode_type::i32});
    builder.block_ends.jump(middle, {test.parameter(0)});
    builder.set_block(middle);
    builder.block_ends.jump(last, {builder.integers.negate(builder.get_parameter(middle, 0))});
    builder.set_block(last);
    builder.block_ends.return_values({builder.integers.bitwise_not(builder.get_parameter(last, 0))});

    expect_optimized(test.program, block_joiner::run, R"(

  block 0 (%0: i32):
    %1 = negate i32 %0
    %2 = bitwise_not i32 %1
    return %2
)");
}

TEST(block_joiner, block_with_two_ways_to_it_stays) {
    built_function test({.parameters = {bytecode_type::boolean}});
    auto &builder = test.builder;
    const auto first = builder.add_block();
    const auto end = builder.add_block();
    builder.block_ends.branch(test.parameter(0), {.block = first, .arguments = {}}, {.block = end, .arguments = {}});
    builder.set_block(first);
    builder.block_ends.jump(end);
    builder.set_block(end);
    builder.block_ends.return_values();

    expect_optimized(test.program, block_joiner::run, R"(

  block 0 (%0: bool):
    branch %0, block 1, block 2

  block 1:
    jump block 2

  block 2:
    return
)");
}

TEST(block_joiner, block_that_jumps_to_itself_stays) {
    built_function test;
    auto &builder = test.builder;
    const auto loop = builder.add_block();
    builder.block_ends.return_values();
    builder.set_block(loop);
    builder.block_ends.jump(loop);

    expect_optimized(test.program, block_joiner::run, R"(

  block 0:
    return

  block 1:
    jump block 1
)");
}
