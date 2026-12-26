//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/repeated/equal_instructions.hpp>
#include <shared/bytecode/block_dominance.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <tests/bytecode/built_function.hpp>

using shade::bytecode_type;

//many instructions in the smallest table for them
TEST(equal_instructions, every_instruction_is_found) {
    constexpr uint64_t count = 1000;
    built_function test;

    for (int time = 0; time < 2; ++time) {
        for (uint64_t value = 0; value < count; ++value) {
            test.builder.constants.address(value * 4096);
        }
    }

    test.builder.block_ends.return_values();
    const shade::block_dominance dominance(test.function());
    shade::equal_instructions equal(test.function(), dominance, count);
    const auto &instructions = test.function().blocks[0].instructions;

    for (size_t index = 0; index < count; ++index) {
        EXPECT_FALSE(equal.find_or_add(instructions[index], shade::block_number{0}).has_value());
    }

    for (size_t index = 0; index < count; ++index) {
        EXPECT_EQ(equal.find_or_add(instructions[count + index], shade::block_number{0}), instructions[index].result);
    }
}
