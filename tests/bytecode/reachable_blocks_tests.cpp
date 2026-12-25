//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/reachable_blocks.hpp>

#include "built_function.hpp"

TEST(reachable_blocks, follows_every_target) {
    built_function test{{.parameters = {shade::bytecode_type::boolean}}};
    auto &builder = test.builder;
    const auto loop = builder.add_block();
    const auto unreachable = builder.add_block();
    const auto end = builder.add_block();
    builder.block_ends.jump(loop);
    builder.set_block(loop);
    builder.block_ends.branch(test.parameter(0), {.block = loop, .arguments = {}}, {.block = end, .arguments = {}});
    builder.set_block(unreachable);
    builder.block_ends.jump(end);
    builder.set_block(end);
    builder.block_ends.return_values();
    const shade::reachable_blocks blocks(test.function());

    EXPECT_TRUE(blocks.contains(shade::block_number{0}));
    EXPECT_TRUE(blocks.contains(loop));
    EXPECT_TRUE(blocks.contains(end));
    EXPECT_FALSE(blocks.contains(unreachable));
}
