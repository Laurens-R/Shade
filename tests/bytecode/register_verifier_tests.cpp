//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <utility>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>

#include "built_function.hpp"

using shade::block_number;
using shade::bytecode_type;
using shade::function_number;

TEST(register_verifier, value_after_its_use) {
    built_function test;
    test.builder.integers.negate(test.builder.constants.integer(bytecode_type::i32, 1));
    test.builder.block_ends.return_values();
    EXPECT_EQ(test.find_error(), "");

    auto &instructions = test.function().blocks[0].instructions;
    std::swap(instructions[0], instructions[1]);
    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (negate): Register %0 does not have a value yet on every path.");
}

TEST(register_verifier, instruction_uses_its_own_result) {
    built_function test({.parameters = {bytecode_type::i32}});
    const auto result = test.builder.integers.negate(test.parameter(0));
    test.function().operands[0] = result;
    test.builder.block_ends.return_values();

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (negate): Register %1 does not have a value yet on every path.");
}

TEST(register_verifier, register_without_value) {
    built_function test({.parameters = {bytecode_type::i32}});
    test.function().register_types.push_back(bytecode_type::i32);
    test.builder.block_ends.return_values();

    EXPECT_EQ(test.find_error(), "Register %1 never gets a value.");
}

TEST(register_verifier, result_is_a_parameter) {
    built_function test({.parameters = {bytecode_type::i32}});
    test.builder.integers.negate(test.parameter(0));
    test.last_instruction().result = test.parameter(0);
    test.builder.block_ends.return_values();

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (negate): Register %0 gets a value more than once.");
}

TEST(register_verifier, two_blocks_with_the_same_parameter) {
    built_function test({.parameters = {bytecode_type::i32}});
    const auto end = test.builder.add_block({bytecode_type::i32});
    test.builder.block_ends.jump(end, {test.parameter(0)});
    test.builder.set_block(end);
    test.builder.block_ends.return_values();
    test.function().blocks[1].parameters[0] = test.parameter(0);

    EXPECT_EQ(test.find_error(), "Block 1: Register %0 gets a value more than once.");
}

TEST(register_verifier, second_result_of_a_call) {
    built_function test({.parameters = {}, .results = {bytecode_type::i32, bytecode_type::i32}});
    test.set_position();
    const auto results = test.builder.calls.call(function_number{0}, {});
    test.builder.integers.negate(results[1]);
    test.builder.block_ends.return_values(results);
    EXPECT_EQ(test.find_error(), "");

    test.function().blocks[0].instructions[1].result = results[1];
    EXPECT_EQ(test.find_error(), "Block 0, instruction 1 (negate): Register %1 gets a value more than once.");
}

TEST(register_verifier, value_of_a_dominating_block) {
    built_function test({.parameters = {bytecode_type::boolean}, .results = {bytecode_type::i32}});
    const auto value = test.builder.constants.integer(bytecode_type::i32, 1);
    const auto if_true = test.builder.add_block();
    const auto end = test.builder.add_block();
    test.builder.block_ends.branch(test.parameter(0), {.block = if_true, .arguments = {}}, {.block = end, .arguments = {}});
    test.builder.set_block(if_true);
    test.builder.integers.negate(value);
    test.builder.block_ends.jump(end);
    test.builder.set_block(end);
    test.builder.block_ends.return_values({value});

    EXPECT_EQ(test.find_error(), "");
}

TEST(register_verifier, value_of_only_one_path) {
    built_function test({.parameters = {bytecode_type::boolean}, .results = {bytecode_type::i32}});
    const auto if_true = test.builder.add_block();
    const auto end = test.builder.add_block();
    test.builder.block_ends.branch(test.parameter(0), {.block = if_true, .arguments = {}}, {.block = end, .arguments = {}});
    test.builder.set_block(if_true);
    const auto value = test.builder.constants.integer(bytecode_type::i32, 1);
    test.builder.block_ends.jump(end);
    test.builder.set_block(end);
    test.builder.block_ends.return_values({value});

    EXPECT_EQ(test.find_error(), "Block 2, instruction 0 (return): Register %1 does not have a value yet on every path.");
}

TEST(register_verifier, argument_with_the_value_of_another_path) {
    built_function test({.parameters = {bytecode_type::boolean}});
    const auto if_true = test.builder.add_block();
    const auto if_false = test.builder.add_block();
    const auto end = test.builder.add_block({bytecode_type::i32});
    test.builder.block_ends.branch(test.parameter(0), {.block = if_true, .arguments = {}}, {.block = if_false, .arguments = {}});
    test.builder.set_block(if_true);
    const auto value = test.builder.constants.integer(bytecode_type::i32, 1);
    test.builder.block_ends.jump(end, {value});
    test.builder.set_block(if_false);
    test.builder.block_ends.jump(end, {value});
    test.builder.set_block(end);
    test.builder.block_ends.return_values();

    EXPECT_EQ(test.find_error(), "Block 2, instruction 0 (jump): Register %2 does not have a value yet on every path.");
}

TEST(register_verifier, value_of_a_loop_body_in_its_condition) {
    built_function test;
    const auto condition = test.builder.add_block();
    const auto body = test.builder.add_block();
    const auto end = test.builder.add_block();
    test.builder.block_ends.jump(condition);
    test.builder.set_block(body);
    const auto value = test.builder.constants.boolean(true);
    test.builder.block_ends.jump(condition);
    test.builder.set_block(condition);
    test.builder.block_ends.branch(value, {.block = body, .arguments = {}}, {.block = end, .arguments = {}});
    test.builder.set_block(end);
    test.builder.block_ends.return_values();

    EXPECT_EQ(test.find_error(), "Block 1, instruction 0 (branch): Register %0 does not have a value yet on every path.");
}

TEST(register_verifier, unreachable_block_uses_values_of_other_blocks) {
    built_function test;
    const auto other = test.builder.add_block();
    const auto unreachable = test.builder.add_block();
    test.builder.block_ends.jump(other);
    test.builder.set_block(other);
    const auto value = test.builder.constants.integer(bytecode_type::i32, 1);
    test.builder.block_ends.return_values();
    test.builder.set_block(unreachable);
    test.builder.integers.negate(value);
    test.builder.block_ends.return_values();

    EXPECT_EQ(test.find_error(), "");
}

TEST(register_verifier, order_in_an_unreachable_block) {
    built_function test;
    const auto unreachable = test.builder.add_block();
    test.builder.block_ends.return_values();
    test.builder.set_block(unreachable);
    test.builder.integers.negate(test.builder.constants.integer(bytecode_type::i32, 1));
    test.builder.block_ends.return_values();
    EXPECT_EQ(test.find_error(), "");

    auto &instructions = test.function().blocks[1].instructions;
    std::swap(instructions[0], instructions[1]);
    EXPECT_EQ(test.find_error(), "Block 1, instruction 0 (negate): Register %0 does not have a value yet on every path.");
}

TEST(register_verifier, reachable_block_uses_value_of_an_unreachable_block) {
    built_function test;
    const auto unreachable = test.builder.add_block();
    test.builder.set_block(unreachable);
    const auto value = test.builder.constants.integer(bytecode_type::i32, 1);
    test.builder.block_ends.return_values();
    test.builder.set_block(block_number{0});
    test.builder.integers.negate(value);
    test.builder.block_ends.return_values();

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (negate): Register %0 does not have a value yet on every path.");
}
