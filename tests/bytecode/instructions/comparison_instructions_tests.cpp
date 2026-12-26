//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instructions/comparison_instructions.hpp>

#include "../built_function.hpp"

using shade::bytecode_type;
using shade::comparison_instructions;
using shade::register_number;

namespace {
    using method = register_number (comparison_instructions::*)(register_number, register_number);
    using named_methods = std::vector<std::pair<method, std::string>>;

    const named_methods equality_methods = {
        {&comparison_instructions::equal, "equal"},
        {&comparison_instructions::not_equal, "not_equal"}
    };

    const named_methods order_methods = {
        {&comparison_instructions::less_signed, "less_signed"},
        {&comparison_instructions::less_equal_signed, "less_equal_signed"},
        {&comparison_instructions::less_unsigned, "less_unsigned"},
        {&comparison_instructions::less_equal_unsigned, "less_equal_unsigned"}
    };

    const named_methods float_methods = {
        {&comparison_instructions::float_equal, "float_equal"},
        {&comparison_instructions::float_not_equal, "float_not_equal"},
        {&comparison_instructions::float_less, "float_less"},
        {&comparison_instructions::float_less_equal, "float_less_equal"}
    };

    void expect_correct(const named_methods &methods, const std::vector<bytecode_type> &types) {
        for (const auto &[add_instruction, name] : methods) {
            for (const auto type : types) {
                built_function test({.parameters = {type, type}, .results = {bytecode_type::boolean}});
                const auto result = (test.builder.comparisons.*add_instruction)(test.parameter(0), test.parameter(1));

                EXPECT_EQ(test.print_last(), "%2 = " + name + " " + std::string(shade::get_name(type)) + " %0, %1");
                EXPECT_EQ(test.builder.get_type(result), bytecode_type::boolean) << name;
                test.builder.block_ends.return_values({result});
                EXPECT_EQ(test.find_error(), "") << name;
            }
        }
    }

    void expect_wrong_type(const named_methods &methods, const std::vector<bytecode_type> &types, const std::string &error) {
        for (const auto &[add_instruction, name] : methods) {
            for (const auto type : types) {
                built_function test({.parameters = {type, type}});
                (test.builder.comparisons.*add_instruction)(test.parameter(0), test.parameter(1));
                test.builder.block_ends.return_values({});

                EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (" + name + "): " + error);
            }
        }
    }
}

TEST(comparison_instructions, equality) {
    expect_correct(equality_methods, {bytecode_type::i8, bytecode_type::i16, bytecode_type::i32, bytecode_type::i64, bytecode_type::boolean, bytecode_type::address});
}

TEST(comparison_instructions, order_of_integers) {
    expect_correct(order_methods, {bytecode_type::i8, bytecode_type::i16, bytecode_type::i32, bytecode_type::i64});
}

TEST(comparison_instructions, floating_point_numbers) {
    expect_correct(float_methods, {bytecode_type::f32, bytecode_type::f64});
}

TEST(comparison_instructions, logical_not) {
    built_function test({.parameters = {bytecode_type::boolean}, .results = {bytecode_type::boolean}});
    const auto result = test.builder.comparisons.logical_not(test.parameter(0));

    EXPECT_EQ(test.print_last(), "%1 = logical_not %0");
    EXPECT_EQ(test.builder.get_type(result), bytecode_type::boolean);
    test.builder.block_ends.return_values({result});
    EXPECT_EQ(test.find_error(), "");
}

TEST(comparison_instructions, equality_of_a_wrong_type) {
    expect_wrong_type(equality_methods, {bytecode_type::f32, bytecode_type::f64}, "The type must be an integer, a bool or an address.");
}

TEST(comparison_instructions, order_of_a_wrong_type) {
    expect_wrong_type(order_methods, {bytecode_type::f32, bytecode_type::f64, bytecode_type::boolean, bytecode_type::address}, "The type must be an integer.");
}

TEST(comparison_instructions, floating_point_comparison_of_a_wrong_type) {
    expect_wrong_type(float_methods, {bytecode_type::i32, bytecode_type::i64, bytecode_type::boolean, bytecode_type::address}, "The type must be a floating-point number.");
}

TEST(comparison_instructions, logical_not_of_a_wrong_type) {
    for (const auto type : {bytecode_type::i8, bytecode_type::f32, bytecode_type::address}) {
        built_function test({.parameters = {type}});
        test.builder.comparisons.logical_not(test.parameter(0));
        test.builder.block_ends.return_values({});

        EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (logical_not): The operand must be a bool.");
    }
}

TEST(comparison_instructions, operands_with_different_types) {
    const std::vector<std::pair<bytecode_type, bytecode_type>> cases = {
        {bytecode_type::i32, bytecode_type::i64},
        {bytecode_type::i8, bytecode_type::boolean},
        {bytecode_type::address, bytecode_type::i64}
    };

    for (const auto &[left, right] : cases) {
        built_function test({.parameters = {left, right}});
        test.builder.comparisons.equal(test.parameter(0), test.parameter(1));
        test.builder.block_ends.return_values({});

        EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (equal): The operands must have the type of the instruction.");
    }
}

TEST(comparison_instructions, result_is_not_a_bool) {
    built_function test({.parameters = {bytecode_type::i32, bytecode_type::i32}});
    const auto result = test.builder.comparisons.equal(test.parameter(0), test.parameter(1));
    test.function().register_types[shade::get_index(result)] = bytecode_type::i32;
    test.builder.block_ends.return_values({});

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (equal): The result must be a bool.");
}

TEST(comparison_instructions, result_of_logical_not_is_not_a_bool) {
    built_function test({.parameters = {bytecode_type::boolean}});
    const auto result = test.builder.comparisons.logical_not(test.parameter(0));
    test.function().register_types[shade::get_index(result)] = bytecode_type::i8;
    test.builder.block_ends.return_values({});

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (logical_not): The result must be a bool.");
}

TEST(comparison_instructions, select) {
    for (const auto type : {bytecode_type::i8, bytecode_type::i16, bytecode_type::i32, bytecode_type::i64, bytecode_type::f32, bytecode_type::f64, bytecode_type::boolean, bytecode_type::address}) {
        built_function test({.parameters = {bytecode_type::boolean, type, type}, .results = {type}});
        const auto result = test.builder.comparisons.select(test.parameter(0), test.parameter(1), test.parameter(2));

        EXPECT_EQ(test.print_last(), "%3 = select " + std::string(shade::get_name(type)) + " %0, %1, %2");
        EXPECT_EQ(test.builder.get_type(result), type);
        test.builder.block_ends.return_values({result});
        EXPECT_EQ(test.find_error(), "");
    }
}

TEST(comparison_instructions, condition_of_select_is_not_a_bool) {
    for (const auto type : {bytecode_type::i8, bytecode_type::f64, bytecode_type::address}) {
        built_function test({.parameters = {type}});
        test.builder.comparisons.select(test.parameter(0), test.parameter(0), test.parameter(0));
        test.builder.block_ends.return_values({});

        EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (select): The condition must be a bool.");
    }
}

TEST(comparison_instructions, select_with_different_types) {
    const std::vector<std::pair<bytecode_type, bytecode_type>> cases = {
        {bytecode_type::i32, bytecode_type::i64},
        {bytecode_type::i64, bytecode_type::address},
        {bytecode_type::f32, bytecode_type::i32}
    };

    for (const auto &[if_true, if_false] : cases) {
        built_function test({.parameters = {bytecode_type::boolean, if_true, if_false}});
        test.builder.comparisons.select(test.parameter(0), test.parameter(1), test.parameter(2));
        test.builder.block_ends.return_values({});

        EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (select): The values and the result must have the type of the instruction.");
    }
}

TEST(comparison_instructions, result_of_select_has_another_type) {
    built_function test({.parameters = {bytecode_type::boolean, bytecode_type::i32}});
    const auto result = test.builder.comparisons.select(test.parameter(0), test.parameter(1), test.parameter(1));
    test.function().register_types[shade::get_index(result)] = bytecode_type::i64;
    test.builder.block_ends.return_values({});

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (select): The values and the result must have the type of the instruction.");
}
