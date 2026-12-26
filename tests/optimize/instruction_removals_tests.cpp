//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/instruction_removals.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <tests/bytecode/built_function.hpp>

TEST(instruction_removals, instructions_of_several_blocks) {
    built_function test;
    const auto end = test.builder.add_block();

    for (const uint64_t value : {0, 1, 2}) {
        test.builder.constants.address(value);
    }

    test.builder.block_ends.jump(end);
    test.builder.set_block(end);
    test.builder.constants.address(3);
    test.builder.block_ends.return_values();

    shade::instruction_removals removals(test.function());
    removals.add(shade::block_number{0}, 1);
    removals.add(end, 0);
    removals.apply(test.function());

    const auto &blocks = test.function().blocks;
    ASSERT_EQ(blocks[0].instructions.size(), 3);
    EXPECT_EQ(blocks[0].instructions[0].fixed_value, 0);
    EXPECT_EQ(blocks[0].instructions[1].fixed_value, 2);
    EXPECT_EQ(blocks[1].instructions.size(), 1);
}
