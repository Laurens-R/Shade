//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <string>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>

#include "../built_function.hpp"

using shade::bytecode_type;

TEST(block_end_instructions, jump) {
    built_function test;
    const auto block = test.builder.add_block();
    test.builder.block_ends.jump(block);

    EXPECT_EQ(test.print_last(), "jump block 1");
    EXPECT_EQ(test.last_instruction().result_count, 0);
    test.builder.set_block(block);
    test.builder.block_ends.return_values();
    EXPECT_EQ(test.find_error(), "");
}

TEST(block_end_instructions, jump_with_argument) {
    built_function test({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}});
    const auto block = test.builder.add_block({bytecode_type::i32});
    test.builder.block_ends.jump(block, {test.parameter(0)});

    EXPECT_EQ(test.print_last(), "jump block 1(%0)");
    test.builder.set_block(block);
    test.builder.block_ends.return_values({test.builder.get_parameter(block, 0)});
    EXPECT_EQ(test.find_error(), "");
}

TEST(block_end_instructions, branch) {
    built_function test({.parameters = {bytecode_type::boolean, bytecode_type::i32}});
    const auto if_true = test.builder.add_block();
    const auto if_false = test.builder.add_block({bytecode_type::i32});
    test.builder.block_ends.branch(test.parameter(0), {.block = if_true, .arguments = {}}, {.block = if_false, .arguments = {test.parameter(1)}});

    EXPECT_EQ(test.print_last(), "branch %0, block 1, block 2(%1)");
    EXPECT_EQ(test.last_instruction().result_count, 0);
    test.builder.set_block(if_true);
    test.builder.block_ends.return_values();
    test.builder.set_block(if_false);
    test.builder.block_ends.return_values();
    EXPECT_EQ(test.find_error(), "");
}

TEST(block_end_instructions, branch_with_a_condition_that_is_not_a_bool) {
    built_function test({.parameters = {bytecode_type::i32}});
    const auto if_true = test.builder.add_block();
    const auto if_false = test.builder.add_block();
    test.builder.block_ends.branch(test.parameter(0), {.block = if_true, .arguments = {}}, {.block = if_false, .arguments = {}});
    test.builder.set_block(if_true);
    test.builder.block_ends.return_values();
    test.builder.set_block(if_false);
    test.builder.block_ends.return_values();

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (branch): The condition must be a bool.");
}

TEST(block_end_instructions, return_without_values) {
    built_function test;
    test.builder.block_ends.return_values();

    EXPECT_EQ(test.print_last(), "return");
    EXPECT_EQ(test.last_instruction().result_count, 0);
    EXPECT_EQ(test.find_error(), "");
}

TEST(block_end_instructions, return_with_one_value) {
    built_function test({.parameters = {bytecode_type::f32}, .results = {bytecode_type::f32}});
    test.builder.block_ends.return_values({test.parameter(0)});

    EXPECT_EQ(test.print_last(), "return %0");
    EXPECT_EQ(test.find_error(), "");
}

TEST(block_end_instructions, return_with_two_values) {
    built_function test({.parameters = {bytecode_type::address, bytecode_type::i64}, .results = {bytecode_type::address, bytecode_type::i64}});
    test.builder.block_ends.return_values({test.parameter(0), test.parameter(1)});

    EXPECT_EQ(test.print_last(), "return %0, %1");
    EXPECT_EQ(test.find_error(), "");
}

TEST(block_end_instructions, return_with_another_number_of_values) {
    const std::string error = "Block 0, instruction 0 (return): The number of values must be that of the results of the function.";

    built_function without_value({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}});
    without_value.builder.block_ends.return_values();
    EXPECT_EQ(without_value.find_error(), error);

    built_function with_extra_value({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}});
    with_extra_value.builder.block_ends.return_values({with_extra_value.parameter(0), with_extra_value.parameter(0)});
    EXPECT_EQ(with_extra_value.find_error(), error);
}

TEST(block_end_instructions, return_with_another_type) {
    built_function test({.parameters = {bytecode_type::address, bytecode_type::i32}, .results = {bytecode_type::address, bytecode_type::i64}});
    test.builder.block_ends.return_values({test.parameter(0), test.parameter(1)});

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (return): The values must have the types of the results of the function.");
}

TEST(block_end_instructions, exit) {
    built_function test({.parameters = {bytecode_type::i32}, .results = {bytecode_type::f64}});
    test.builder.block_ends.exit(test.parameter(0));

    EXPECT_EQ(test.print_last(), "exit %0");
    EXPECT_EQ(test.last_instruction().result_count, 0);
    EXPECT_EQ(test.find_error(), "");
}

TEST(block_end_instructions, exit_with_another_type) {
    built_function test({.parameters = {bytecode_type::i64}});
    test.builder.block_ends.exit(test.parameter(0));

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (exit): The code must be an i32.");
}

TEST(block_end_instructions, position_is_not_stored) {
    built_function test;
    const auto block = test.builder.add_block();
    test.builder.set_position({.file = shade::file_number{0}, .line = 12});
    test.builder.block_ends.jump(block);

    EXPECT_EQ(test.last_instruction().position, shade::no_position);
    EXPECT_TRUE(test.function().positions.empty());
}
