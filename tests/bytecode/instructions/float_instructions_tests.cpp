//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instructions/float_instructions.hpp>

#include "../built_function.hpp"

using shade::bytecode_type;
using shade::float_instructions;
using shade::register_number;

TEST(float_instructions, instructions_with_two_operands) {
    using method = register_number (float_instructions::*)(register_number, register_number);

    const std::vector<std::pair<method, std::string>> cases = {
        {&float_instructions::add, "float_add"},
        {&float_instructions::subtract, "float_subtract"},
        {&float_instructions::multiply, "float_multiply"},
        {&float_instructions::divide, "float_divide"},
        {&float_instructions::remainder, "float_remainder"}
    };

    for (const auto &[add_instruction, name] : cases) {
        for (const auto type : {bytecode_type::f32, bytecode_type::f64}) {
            built_function test({.parameters = {type, type}, .results = {type}});
            const auto result = (test.builder.floats.*add_instruction)(test.parameter(0), test.parameter(1));

            EXPECT_EQ(test.print_last(), "%2 = " + name + " " + std::string(shade::get_name(type)) + " %0, %1");
            EXPECT_EQ(test.builder.get_type(result), type) << name;
            test.builder.block_ends.return_values({result});
            EXPECT_EQ(test.find_error(), "") << name;
        }
    }
}

TEST(float_instructions, negate) {
    built_function test({.parameters = {bytecode_type::f32}, .results = {bytecode_type::f32}});
    const auto result = test.builder.floats.negate(test.parameter(0));

    EXPECT_EQ(test.print_last(), "%1 = float_negate f32 %0");
    EXPECT_EQ(test.builder.get_type(result), bytecode_type::f32);
    test.builder.block_ends.return_values({result});
    EXPECT_EQ(test.find_error(), "");
}

TEST(float_instructions, operands_with_different_types) {
    built_function test({.parameters = {bytecode_type::f32, bytecode_type::f64}});
    test.builder.floats.add(test.parameter(0), test.parameter(1));
    test.builder.block_ends.return_values({});

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (float_add): The operands must have the type of the instruction.");
}

TEST(float_instructions, type_is_not_a_floating_point_number) {
    for (const auto type : {bytecode_type::i32, bytecode_type::i64, bytecode_type::boolean, bytecode_type::address}) {
        built_function test({.parameters = {type}});
        test.builder.floats.negate(test.parameter(0));
        test.builder.block_ends.return_values({});

        EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (float_negate): The type must be a floating-point number.");
    }
}

TEST(float_instructions, result_with_another_type) {
    built_function test({.parameters = {bytecode_type::f64}});
    const auto result = test.builder.floats.negate(test.parameter(0));
    test.function().register_types[shade::get_index(result)] = bytecode_type::f32;
    test.builder.block_ends.return_values({});

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (float_negate): The result must have the type of the instruction.");
}
