//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_size.hpp>
#include <shared/bytecode/bytecode_type.hpp>

#include "built_function.hpp"

using shade::bytecode_size;
using shade::bytecode_type;

TEST(bytecode_size, instructions_and_operands) {
    built_function test({.parameters = {bytecode_type::i32, bytecode_type::i32}, .results = {bytecode_type::i32}});
    const auto sum = test.builder.integers.add(test.parameter(0), test.parameter(1));
    EXPECT_EQ(bytecode_size::get_size(test.function()), 3);

    test.builder.block_ends.return_values({sum});
    EXPECT_EQ(bytecode_size::get_size(test.function()), 5);
}

TEST(bytecode_size, arguments_of_blocks) {
    built_function test({.parameters = {bytecode_type::i32}});
    const auto next = test.builder.add_block({bytecode_type::i32, bytecode_type::i32});
    test.builder.block_ends.jump(next, {test.parameter(0), test.parameter(0)});
    test.builder.set_block(next);
    test.builder.block_ends.return_values();

    EXPECT_EQ(bytecode_size::get_size(test.function()), 4);
}

TEST(bytecode_size, object_of_a_call) {
    built_function test({.parameters = {bytecode_type::i32}, .has_object = true});
    test.program.files = {"main.shade"};
    test.builder.calls.call(shade::function_number{0}, {test.parameter(0), test.parameter(1)});
    //the call and its two operands
    EXPECT_EQ(bytecode_size::get_size(test.function()), 3);

    test.program.signatures.push_back(test.function().signature);
    test.builder.calls.call_address(test.parameter(1), shade::signature_number{0}, {test.parameter(0), test.parameter(1)});
    EXPECT_EQ(bytecode_size::get_size(test.function()), 7);
}

TEST(bytecode_size, all_functions_of_a_program) {
    built_function test;
    test.builder.block_ends.return_values();
    test.program.functions.push_back(test.function());

    //the return of each one, and 8 for each function itself
    EXPECT_EQ(bytecode_size::get_size_in_program(test.function()), 9);
    EXPECT_EQ(bytecode_size::get_size(test.program), 18);
}
