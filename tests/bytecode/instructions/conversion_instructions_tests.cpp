//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instructions/conversion_instructions.hpp>

#include "../built_function.hpp"

using shade::bytecode_type;
using shade::conversion_instructions;
using shade::register_number;

namespace {
    using typed_method = register_number (conversion_instructions::*)(register_number, bytecode_type);
    using fixed_method = register_number (conversion_instructions::*)(register_number);

    struct typed_case {
        typed_method add_instruction;
        std::string name;
        bytecode_type from;
        bytecode_type to;
        /// Only for an incorrect conversion.
        std::string error = {};
    };

    struct fixed_case {
        fixed_method add_instruction;
        std::string name;
        bytecode_type from;
        bytecode_type to;
        std::string text;
        /// The error for an operand of another type.
        std::string operand_error;
        /// The error for a result of another type.
        std::string result_error;
    };

    const std::vector<fixed_case> fixed_cases = {
        {&conversion_instructions::float_extend, "float_extend", bytecode_type::f32, bytecode_type::f64, "%1 = float_extend f64 %0", "The operand must be an f32.", "The result must have the type of the instruction."},
        {&conversion_instructions::float_truncate, "float_truncate", bytecode_type::f64, bytecode_type::f32, "%1 = float_truncate f32 %0", "The operand must be an f64.", "The result must have the type of the instruction."},
        {&conversion_instructions::integer_to_address, "integer_to_address", bytecode_type::i64, bytecode_type::address, "%1 = integer_to_address %0", "The operand must be an i64.", "The result must be an address."}
    };
}

TEST(conversion_instructions, correct_types) {
    const std::vector<typed_case> cases = {
        {&conversion_instructions::extend_signed, "extend_signed", bytecode_type::i8, bytecode_type::i16},
        {&conversion_instructions::extend_signed, "extend_signed", bytecode_type::i32, bytecode_type::i64},
        {&conversion_instructions::extend_unsigned, "extend_unsigned", bytecode_type::i8, bytecode_type::i64},
        {&conversion_instructions::extend_unsigned, "extend_unsigned", bytecode_type::i16, bytecode_type::i32},
        {&conversion_instructions::extend_unsigned, "extend_unsigned", bytecode_type::boolean, bytecode_type::i8},
        {&conversion_instructions::extend_unsigned, "extend_unsigned", bytecode_type::boolean, bytecode_type::i64},
        {&conversion_instructions::truncate, "truncate", bytecode_type::i64, bytecode_type::i32},
        {&conversion_instructions::truncate, "truncate", bytecode_type::i16, bytecode_type::i8},
        {&conversion_instructions::signed_to_float, "signed_to_float", bytecode_type::i8, bytecode_type::f32},
        {&conversion_instructions::signed_to_float, "signed_to_float", bytecode_type::i64, bytecode_type::f64},
        {&conversion_instructions::unsigned_to_float, "unsigned_to_float", bytecode_type::i32, bytecode_type::f32},
        {&conversion_instructions::unsigned_to_float, "unsigned_to_float", bytecode_type::i64, bytecode_type::f64},
        {&conversion_instructions::float_to_signed, "float_to_signed", bytecode_type::f32, bytecode_type::i64},
        {&conversion_instructions::float_to_signed, "float_to_signed", bytecode_type::f64, bytecode_type::i8},
        {&conversion_instructions::float_to_unsigned, "float_to_unsigned", bytecode_type::f32, bytecode_type::i16},
        {&conversion_instructions::float_to_unsigned, "float_to_unsigned", bytecode_type::f64, bytecode_type::i32}
    };

    for (const auto &conversion : cases) {
        built_function test({.parameters = {conversion.from}, .results = {conversion.to}});
        const auto result = (test.builder.conversions.*conversion.add_instruction)(test.parameter(0), conversion.to);

        EXPECT_EQ(test.print_last(), "%1 = " + conversion.name + " " + std::string(shade::get_name(conversion.to)) + " %0");
        EXPECT_EQ(test.builder.get_type(result), conversion.to) << conversion.name;
        test.builder.block_ends.return_values({result});
        EXPECT_EQ(test.find_error(), "") << conversion.name;
    }
}

TEST(conversion_instructions, wrong_types) {
    const std::string operand_is_not_an_integer = "The operand must be an integer.";
    const std::string operand_is_not_a_float = "The operand must be a floating-point number.";
    const std::string result_is_not_an_integer = "The result must be an integer.";
    const std::string result_is_not_a_float = "The result must be a floating-point number.";
    const std::string result_is_not_larger = "The result must be larger than the operand.";
    const std::string result_is_not_smaller = "The result must be smaller than the operand.";

    const std::vector<typed_case> cases = {
        {&conversion_instructions::extend_signed, "extend_signed", bytecode_type::i32, bytecode_type::i32, result_is_not_larger},
        {&conversion_instructions::extend_signed, "extend_signed", bytecode_type::i64, bytecode_type::i32, result_is_not_larger},
        {&conversion_instructions::extend_signed, "extend_signed", bytecode_type::boolean, bytecode_type::i32, operand_is_not_an_integer},
        {&conversion_instructions::extend_signed, "extend_signed", bytecode_type::f32, bytecode_type::i64, operand_is_not_an_integer},
        {&conversion_instructions::extend_signed, "extend_signed", bytecode_type::i32, bytecode_type::f64, result_is_not_an_integer},
        {&conversion_instructions::extend_unsigned, "extend_unsigned", bytecode_type::i8, bytecode_type::i8, result_is_not_larger},
        {&conversion_instructions::extend_unsigned, "extend_unsigned", bytecode_type::i16, bytecode_type::i8, result_is_not_larger},
        {&conversion_instructions::extend_unsigned, "extend_unsigned", bytecode_type::address, bytecode_type::i64, "The operand must be an integer or a bool."},
        {&conversion_instructions::extend_unsigned, "extend_unsigned", bytecode_type::i32, bytecode_type::address, result_is_not_an_integer},
        {&conversion_instructions::extend_unsigned, "extend_unsigned", bytecode_type::boolean, bytecode_type::f32, result_is_not_an_integer},
        {&conversion_instructions::truncate, "truncate", bytecode_type::i32, bytecode_type::i32, result_is_not_smaller},
        {&conversion_instructions::truncate, "truncate", bytecode_type::i8, bytecode_type::i16, result_is_not_smaller},
        {&conversion_instructions::truncate, "truncate", bytecode_type::f64, bytecode_type::i32, operand_is_not_an_integer},
        {&conversion_instructions::truncate, "truncate", bytecode_type::i32, bytecode_type::boolean, result_is_not_an_integer},
        {&conversion_instructions::signed_to_float, "signed_to_float", bytecode_type::f32, bytecode_type::f64, operand_is_not_an_integer},
        {&conversion_instructions::signed_to_float, "signed_to_float", bytecode_type::i32, bytecode_type::i64, result_is_not_a_float},
        {&conversion_instructions::unsigned_to_float, "unsigned_to_float", bytecode_type::boolean, bytecode_type::f32, operand_is_not_an_integer},
        {&conversion_instructions::unsigned_to_float, "unsigned_to_float", bytecode_type::i64, bytecode_type::address, result_is_not_a_float},
        {&conversion_instructions::float_to_signed, "float_to_signed", bytecode_type::i32, bytecode_type::i64, operand_is_not_a_float},
        {&conversion_instructions::float_to_signed, "float_to_signed", bytecode_type::f32, bytecode_type::f64, result_is_not_an_integer},
        {&conversion_instructions::float_to_unsigned, "float_to_unsigned", bytecode_type::address, bytecode_type::i64, operand_is_not_a_float},
        {&conversion_instructions::float_to_unsigned, "float_to_unsigned", bytecode_type::f64, bytecode_type::boolean, result_is_not_an_integer}
    };

    for (const auto &conversion : cases) {
        built_function test({.parameters = {conversion.from}});
        (test.builder.conversions.*conversion.add_instruction)(test.parameter(0), conversion.to);
        test.builder.block_ends.return_values({});

        EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (" + conversion.name + "): " + conversion.error);
    }
}

TEST(conversion_instructions, correct_fixed_types) {
    for (const auto &conversion : fixed_cases) {
        built_function test({.parameters = {conversion.from}, .results = {conversion.to}});
        const auto result = (test.builder.conversions.*conversion.add_instruction)(test.parameter(0));

        EXPECT_EQ(test.print_last(), conversion.text);
        EXPECT_EQ(test.builder.get_type(result), conversion.to) << conversion.name;
        test.builder.block_ends.return_values({result});
        EXPECT_EQ(test.find_error(), "") << conversion.name;
    }
}

TEST(conversion_instructions, wrong_operand_for_fixed_types) {
    for (const auto &conversion : fixed_cases) {
        for (const auto type : {conversion.to, bytecode_type::i32, bytecode_type::boolean}) {
            built_function test({.parameters = {type}});
            (test.builder.conversions.*conversion.add_instruction)(test.parameter(0));
            test.builder.block_ends.return_values({});

            EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (" + conversion.name + "): " + conversion.operand_error);
        }
    }
}

TEST(conversion_instructions, wrong_result_for_fixed_types) {
    for (const auto &conversion : fixed_cases) {
        built_function test({.parameters = {conversion.from}});
        const auto result = (test.builder.conversions.*conversion.add_instruction)(test.parameter(0));
        test.function().register_types[shade::get_index(result)] = bytecode_type::i64;
        test.builder.block_ends.return_values({});

        EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (" + conversion.name + "): " + conversion.result_error);
    }
}

TEST(conversion_instructions, wrong_result_and_type_for_fixed_types) {
    built_function test({.parameters = {bytecode_type::f32}});
    const auto result = test.builder.conversions.float_extend(test.parameter(0));
    test.function().register_types[shade::get_index(result)] = bytecode_type::f32;
    test.last_instruction().type = bytecode_type::f32;
    test.builder.block_ends.return_values({});

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (float_extend): The result must be an f64.");
}

TEST(conversion_instructions, result_with_another_type) {
    built_function test({.parameters = {bytecode_type::i8}});
    const auto result = test.builder.conversions.extend_signed(test.parameter(0), bytecode_type::i32);
    test.function().register_types[shade::get_index(result)] = bytecode_type::i64;
    test.builder.block_ends.return_values({});

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (extend_signed): The result must have the type of the instruction.");
}
