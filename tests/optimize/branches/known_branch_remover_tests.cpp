//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/branches/known_branch_remover.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/optimized_function.hpp>

using shade::bytecode_type;
using shade::known_branch_remover;

TEST(known_branch_remover, constant) {
    for (const bool value : {true, false}) {
        built_function test({.results = {bytecode_type::boolean}});
        const auto first = test.builder.add_block({bytecode_type::boolean});
        const auto second = test.builder.add_block({bytecode_type::boolean});
        const auto condition = test.builder.constants.boolean(value);
        test.builder.block_ends.branch(condition, {.block = first, .arguments = {condition}}, {.block = second, .arguments = {condition}});

        for (const auto block : {first, second}) {
            test.builder.set_block(block);
            test.builder.block_ends.return_values({test.builder.get_parameter(block, 0)});
        }

        known_branch_remover::run(test.function());
        EXPECT_EQ(test.find_error(), "");
        test.builder.set_block(shade::block_number{0});
        EXPECT_EQ(test.print_last(), value ? "jump block 1(%2)" : "jump block 2(%2)");
    }
}

TEST(known_branch_remover, equal_targets) {
    for (const bool has_equal_arguments : {true, false}) {
        built_function test({.parameters = {bytecode_type::boolean, bytecode_type::boolean}});
        const auto next = test.builder.add_block({bytecode_type::boolean});
        test.builder.block_ends.branch(test.parameter(0), {.block = next, .arguments = {test.parameter(0)}}, {.block = next, .arguments = {test.parameter(has_equal_arguments ? 0 : 1)}});
        test.builder.set_block(next);
        test.builder.block_ends.return_values();

        known_branch_remover::run(test.function());
        EXPECT_EQ(test.find_error(), "");
        test.builder.set_block(shade::block_number{0});
        EXPECT_EQ(test.print_last(), has_equal_arguments ? "jump block 1(%0)" : "branch %0, block 1(%0), block 1(%1)");
    }
}
