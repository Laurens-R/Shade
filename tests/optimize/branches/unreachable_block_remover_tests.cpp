//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/branches/unreachable_block_remover.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/optimized_function.hpp>

using shade::unreachable_block_remover;

//the first two of these blocks only have a path from each other
TEST(unreachable_block_remover, blocks_without_a_path) {
    built_function test;
    auto &builder = test.builder;
    const auto first = builder.add_block();
    const auto second = builder.add_block();
    const auto end = builder.add_block();
    builder.block_ends.jump(end);
    builder.set_block(first);
    builder.block_ends.jump(second);
    builder.set_block(second);
    builder.block_ends.jump(first);
    builder.set_block(end);
    builder.block_ends.return_values();

    expect_optimized(test.program, unreachable_block_remover::run, R"(

  block 0:
    jump block 1

  block 1:
    return
)");
}
