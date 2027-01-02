//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <optional>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/bytecode_verifier.hpp>
#include <shared/bytecode/function_builder.hpp>

#include "built_function.hpp"

using shade::bytecode_program;
using shade::bytecode_type;
using shade::bytecode_verifier;
using shade::function_builder;
using shade::function_number;
using shade::register_number;

TEST(bytecode_verifier, if_with_else) {
    built_function test({.parameters = {bytecode_type::i32, bytecode_type::i32}, .results = {bytecode_type::i32}});
    auto &builder = test.builder;
    const auto if_true = builder.add_block();
    const auto if_false = builder.add_block();
    const auto end = builder.add_block({bytecode_type::i32});

    const auto is_less = builder.comparisons.less_signed(test.parameter(0), test.parameter(1));
    builder.block_ends.branch(is_less, {.block = if_true, .arguments = {}}, {.block = if_false, .arguments = {}});
    builder.set_block(if_true);
    builder.block_ends.jump(end, {builder.integers.subtract(test.parameter(1), test.parameter(0))});
    builder.set_block(if_false);
    builder.block_ends.jump(end, {builder.integers.subtract(test.parameter(0), test.parameter(1))});
    builder.set_block(end);
    builder.block_ends.return_values({builder.get_parameter(end, 0)});

    EXPECT_EQ(test.find_error(), "");
}

TEST(bytecode_verifier, loop_with_block_parameters) {
    built_function test({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}});
    auto &builder = test.builder;
    const auto condition = builder.add_block({bytecode_type::i32, bytecode_type::i32});
    const auto body = builder.add_block();
    const auto end = builder.add_block({bytecode_type::i32});
    const auto index = builder.get_parameter(condition, 0);
    const auto sum = builder.get_parameter(condition, 1);

    const auto zero = builder.constants.integer(bytecode_type::i32, 0);
    const auto one = builder.constants.integer(bytecode_type::i32, 1);
    builder.block_ends.jump(condition, {zero, zero});
    builder.set_block(condition);
    const auto is_less = builder.comparisons.less_signed(index, test.parameter(0));
    builder.block_ends.branch(is_less, {.block = body, .arguments = {}}, {.block = end, .arguments = {sum}});
    builder.set_block(body);
    const auto next_sum = builder.integers.add(sum, index);
    const auto next_index = builder.integers.add(index, one);
    builder.block_ends.jump(condition, {next_index, next_sum});
    builder.set_block(end);
    builder.block_ends.return_values({builder.get_parameter(end, 0)});

    EXPECT_EQ(test.find_error(), "");
}

TEST(bytecode_verifier, unreachable_blocks) {
    built_function test({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}});
    auto &builder = test.builder;
    const auto first_unreachable = builder.add_block();
    const auto second_unreachable = builder.add_block({bytecode_type::i32});
    builder.block_ends.return_values({test.parameter(0)});
    builder.set_block(first_unreachable);
    builder.block_ends.jump(second_unreachable, {builder.integers.negate(test.parameter(0))});
    builder.set_block(second_unreachable);
    builder.block_ends.return_values({builder.get_parameter(second_unreachable, 0)});

    EXPECT_EQ(test.find_error(), "");
}

TEST(bytecode_verifier, blocks_come_before_instructions) {
    built_function test({.parameters = {bytecode_type::i32}});
    const auto end = test.builder.add_block();
    test.builder.integers.negate(test.parameter(0));
    test.function().operands[0] = register_number{9};
    test.builder.block_ends.jump(end);

    EXPECT_EQ(test.find_error(), "Block 1: The block has no instructions.");
}

TEST(bytecode_verifier, instructions_come_before_registers) {
    built_function test({.parameters = {bytecode_type::i32}});
    const auto result = test.builder.integers.negate(test.parameter(0));
    test.function().operands[0] = result;
    test.builder.integers.negate(test.parameter(0));
    test.last_instruction().type = bytecode_type::i64;
    test.builder.block_ends.return_values();

    EXPECT_EQ(test.find_error(), "Block 0, instruction 1 (negate): The operands must have the type of the instruction.");
}

TEST(bytecode_verifier, tests) {
    built_function test;
    test.builder.block_ends.return_values();
    test.program.tests = {{.path = "m::f", .function = function_number{0}}};
    EXPECT_EQ(bytecode_verifier::find_error(test.program), "Only a test build can have tests.");

    test.program.is_test_build = true;
    EXPECT_EQ(bytecode_verifier::find_error(test.program).value_or(""), "");

    test.program.tests.front().function = function_number{1};
    EXPECT_EQ(bytecode_verifier::find_error(test.program), "The function of the test \"m::f\" does not exist.");
}

TEST(bytecode_verifier, signature_of_a_test) {
    built_function test({.parameters = {bytecode_type::i32}});
    test.builder.block_ends.return_values();
    test.program.is_test_build = true;
    test.program.tests = {{.path = "m::f", .function = function_number{0}}};
    EXPECT_EQ(bytecode_verifier::find_error(test.program), "The test \"m::f\" cannot have parameters or results.");
}

TEST(bytecode_verifier, error_in_a_program_has_the_name_of_the_function) {
    built_function test;
    test.builder.block_ends.return_values();
    test.program.functions.push_back({.name = "main.other"});
    function_builder other(test.program, function_number{1});
    other.constants.boolean(true);
    EXPECT_EQ(bytecode_verifier::find_error(test.program), "Function \"main.other\": Block 0: The last instruction does not end the block.");

    other.block_ends.return_values();
    EXPECT_EQ(bytecode_verifier::find_error(test.program), std::nullopt);
}

TEST(bytecode_verifier, start_function) {
    built_function test;
    test.builder.block_ends.return_values();
    test.program.start_function = function_number{0};
    EXPECT_EQ(bytecode_verifier::find_error(test.program), std::nullopt);

    test.program.start_function = function_number{1};
    EXPECT_EQ(bytecode_verifier::find_error(test.program), "The start function does not exist.");
}

TEST(bytecode_verifier, start_function_cannot_have_parameters_or_results) {
    built_function test({.parameters = {bytecode_type::i32}});
    test.builder.block_ends.return_values();
    test.program.start_function = function_number{0};

    EXPECT_EQ(bytecode_verifier::find_error(test.program), "The start function cannot have parameters or results.");

    built_function with_object({.has_object = true});
    with_object.builder.block_ends.return_values();
    with_object.program.start_function = function_number{0};
    EXPECT_EQ(bytecode_verifier::find_error(with_object.program), "The start function cannot have parameters or results.");
}

TEST(bytecode_verifier, program_without_functions) {
    EXPECT_EQ(bytecode_verifier::find_error(bytecode_program{}), std::nullopt);
}

TEST(bytecode_verifier, end_function) {
    built_function test({.parameters = {bytecode_type::i32}});
    test.builder.block_ends.return_values();
    test.program.end_function = function_number{0};
    EXPECT_EQ(shade::bytecode_verifier::find_error(test.program), "The end function cannot have parameters or results.");

    test.program.end_function = function_number{1};
    EXPECT_EQ(shade::bytecode_verifier::find_error(test.program), "The end function does not exist.");
}
