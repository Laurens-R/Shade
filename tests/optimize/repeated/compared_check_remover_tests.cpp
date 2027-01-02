//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <cstddef>
#include <functional>
#include <utility>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/repeated/repetition_remover.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/opcode.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/loops/built_loop.hpp>

using shade::block_number;
using shade::bytecode_type;
using shade::register_number;

namespace {
    /// The number of `check_bounds` that stay. The code starts after a `branch` on a comparison of the first two of three parameters.
    size_t count_checks_left(const bool is_signed, const std::function<void(built_function &, block_number if_true, block_number if_false)> &add_code) {
        built_function test({.parameters = {bytecode_type::i64, bytecode_type::i64, bytecode_type::i64}});
        test.set_position();
        auto &builder = test.builder;
        const auto if_true = builder.add_block();
        const auto if_false = builder.add_block();
        builder.block_ends.branch(is_signed ? builder.comparisons.less_signed(test.parameter(0), test.parameter(1)) : builder.comparisons.less_unsigned(test.parameter(0), test.parameter(1)), {if_true}, {if_false});
        add_code(test, if_true, if_false);
        EXPECT_EQ(test.find_error(), "");
        shade::repetition_remover::run(test.function());
        EXPECT_EQ(test.find_error(), "");

        return count_instructions(test.function(), shade::opcode::check_bounds);
    }

    /// Checks these parameters in the block, and returns.
    void add_check(built_function &test, const block_number block, const size_t index, const size_t length) {
        test.builder.set_block(block);
        test.builder.checks.check_bounds(test.parameter(index), test.parameter(length));
        test.builder.block_ends.return_values();
    }
}

TEST(compared_check_remover, side_where_the_comparison_is_true) {
    EXPECT_EQ(count_checks_left(false, [](built_function &test, const block_number if_true, const block_number if_false) {
        add_check(test, if_true, 0, 1);
        test.builder.set_block(if_false);
        test.builder.block_ends.return_values();
    }), 0);
}

TEST(compared_check_remover, side_where_it_is_false) {
    EXPECT_EQ(count_checks_left(false, [](built_function &test, const block_number if_true, const block_number if_false) {
        test.builder.set_block(if_true);
        test.builder.block_ends.return_values();
        add_check(test, if_false, 0, 1);
    }), 1);
}

//a negative index is less than the length as well
TEST(compared_check_remover, comparison_with_a_sign) {
    EXPECT_EQ(count_checks_left(true, [](built_function &test, const block_number if_true, const block_number if_false) {
        add_check(test, if_true, 0, 1);
        test.builder.set_block(if_false);
        test.builder.block_ends.return_values();
    }), 1);
}

TEST(compared_check_remover, another_index_or_length) {
    for (const auto &[index, length] : {std::pair(0, 2), std::pair(2, 1), std::pair(1, 0)}) {
        EXPECT_EQ(count_checks_left(false, [&](built_function &test, const block_number if_true, const block_number if_false) {
            add_check(test, if_true, static_cast<size_t>(index), static_cast<size_t>(length));
            test.builder.set_block(if_false);
            test.builder.block_ends.return_values();
        }), 1);
    }
}

TEST(compared_check_remover, block_that_the_other_side_continues_with_too) {
    EXPECT_EQ(count_checks_left(false, [](built_function &test, const block_number if_true, const block_number if_false) {
        test.builder.set_block(if_false);
        test.builder.block_ends.jump(if_true);
        add_check(test, if_true, 0, 1);
    }), 1);
}

//the blocks that are dominated stay certain, whatever is visited in between
TEST(compared_check_remover, blocks_further_on) {
    EXPECT_EQ(count_checks_left(false, [](built_function &test, const block_number if_true, const block_number if_false) {
        auto &builder = test.builder;
        const auto left = builder.add_block();
        const auto right = builder.add_block();
        builder.set_block(if_true);
        builder.block_ends.branch(builder.comparisons.less_unsigned(test.parameter(2), test.parameter(1)), {left}, {right});
        builder.set_block(left);
        builder.checks.check_bounds(test.parameter(0), test.parameter(1));
        builder.checks.check_bounds(test.parameter(2), test.parameter(1));
        builder.block_ends.return_values();
        builder.set_block(right);
        builder.checks.check_bounds(test.parameter(0), test.parameter(1));
        builder.checks.check_bounds(test.parameter(2), test.parameter(1));
        builder.block_ends.return_values();
        builder.set_block(if_false);
        builder.block_ends.return_values();
    }), 1);
}
