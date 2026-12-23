//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instructions/integer_instructions.hpp>

#include "../built_function.hpp"

using shade::bytecode_type;
using shade::integer_instructions;
using shade::register_number;

TEST(integer_instructions, instructions_with_two_operands) {
    using method = register_number (integer_instructions::*)(register_number, register_number);

    const std::vector<std::pair<method, std::string>> cases = {
        {&integer_instructions::add, "add"},
        {&integer_instructions::subtract, "subtract"},
        {&integer_instructions::multiply, "multiply"},
        {&integer_instructions::divide_signed, "divide_signed"},
        {&integer_instructions::divide_unsigned, "divide_unsigned"},
        {&integer_instructions::remainder_signed, "remainder_signed"},
        {&integer_instructions::remainder_unsigned, "remainder_unsigned"},
        {&integer_instructions::bitwise_and, "bitwise_and"},
        {&integer_instructions::bitwise_or, "bitwise_or"},
        {&integer_instructions::bitwise_xor, "bitwise_xor"},
        {&integer_instructions::shift_left, "shift_left"},
        {&integer_instructions::shift_right_signed, "shift_right_signed"},
        {&integer_instructions::shift_right_unsigned, "shift_right_unsigned"}
    };

    for (const auto &[add_instruction, name] : cases) {
        built_function test({.parameters = {bytecode_type::i16, bytecode_type::i16}, .results = {bytecode_type::i16}});
        const auto result = (test.builder.integers.*add_instruction)(test.parameter(0), test.parameter(1));

        EXPECT_EQ(test.print_last(), "%2 = " + name + " i16 %0, %1");
        test.builder.block_ends.return_values({result});
        EXPECT_EQ(test.find_error(), "") << name;
    }
}

TEST(integer_instructions, instructions_with_one_operand) {
    built_function test({.parameters = {bytecode_type::i64}, .results = {bytecode_type::i64}});
    const auto negated = test.builder.integers.negate(test.parameter(0));
    EXPECT_EQ(test.print_last(), "%1 = negate i64 %0");

    const auto inverted = test.builder.integers.bitwise_not(negated);
    EXPECT_EQ(test.print_last(), "%2 = bitwise_not i64 %1");

    test.builder.block_ends.return_values({inverted});
    EXPECT_EQ(test.find_error(), "");
}

TEST(integer_instructions, operands_with_different_types) {
    built_function test({.parameters = {bytecode_type::i32, bytecode_type::i64}});
    test.builder.integers.add(test.parameter(0), test.parameter(1));
    test.builder.block_ends.return_values({});

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (add): The operands must have the type of the instruction.");
}

TEST(integer_instructions, type_is_not_an_integer) {
    for (const auto type : {bytecode_type::f64, bytecode_type::boolean, bytecode_type::address}) {
        built_function test({.parameters = {type}});
        test.builder.integers.negate(test.parameter(0));
        test.builder.block_ends.return_values({});

        EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (negate): The type must be an integer.");
    }
}

TEST(integer_instructions, result_with_another_type) {
    built_function test({.parameters = {bytecode_type::i32}});
    const auto result = test.builder.integers.negate(test.parameter(0));
    test.function().register_types[shade::get_index(result)] = bytecode_type::i8;
    test.builder.block_ends.return_values({});

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (negate): The result must have the type of the instruction.");
}
