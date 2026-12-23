//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instructions/check_instructions.hpp>
#include <shared/bytecode/runtime_error_kind.hpp>

#include "../built_function.hpp"

using shade::bytecode_position;
using shade::bytecode_type;
using shade::check_instructions;
using shade::register_number;
using shade::runtime_error_kind;

TEST(check_instructions, checks_of_an_address) {
    using method = void (check_instructions::*)(register_number);

    const std::vector<std::pair<method, std::string>> cases = {
        {&check_instructions::check_null, "check_null"},
        {&check_instructions::check_released, "check_released"}
    };

    for (const auto &[add_instruction, name] : cases) {
        built_function test({.parameters = {bytecode_type::address}});
        test.set_position();
        (test.builder.checks.*add_instruction)(test.parameter(0));

        EXPECT_EQ(test.print_last(), name + " %0 at 0:12");
        EXPECT_EQ(test.last_instruction().result_count, 0);
        test.builder.block_ends.return_values();
        EXPECT_EQ(test.find_error(), "") << name;
    }

    for (const auto &[add_instruction, name] : cases) {
        built_function test({.parameters = {bytecode_type::i64}});
        test.set_position();
        (test.builder.checks.*add_instruction)(test.parameter(0));
        test.builder.block_ends.return_values();

        EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (" + name + "): The operand must be an address.");
    }
}

TEST(check_instructions, check_bounds) {
    built_function test({.parameters = {bytecode_type::i64, bytecode_type::i64}});
    test.set_position();
    test.builder.checks.check_bounds(test.parameter(0), test.parameter(1));

    EXPECT_EQ(test.print_last(), "check_bounds %0, %1 at 0:12");
    EXPECT_EQ(test.last_instruction().result_count, 0);
    test.builder.block_ends.return_values();
    EXPECT_EQ(test.find_error(), "");
}

TEST(check_instructions, check_bounds_with_another_type) {
    const std::vector<std::vector<bytecode_type>> cases = {
        {bytecode_type::i32, bytecode_type::i64},
        {bytecode_type::i64, bytecode_type::i32}
    };

    for (const auto &types : cases) {
        built_function test({.parameters = types});
        test.set_position();
        test.builder.checks.check_bounds(test.parameter(0), test.parameter(1));
        test.builder.block_ends.return_values();

        EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (check_bounds): The index and the length must be an i64.");
    }
}

TEST(check_instructions, check_divisor) {
    const std::vector<std::pair<bytecode_type, std::string>> cases = {
        {bytecode_type::i8, "i8"},
        {bytecode_type::i16, "i16"},
        {bytecode_type::i32, "i32"},
        {bytecode_type::i64, "i64"}
    };

    for (const auto &[type, name] : cases) {
        built_function test({.parameters = {type}});
        test.set_position();
        test.builder.checks.check_divisor(test.parameter(0));

        EXPECT_EQ(test.print_last(), "check_divisor " + name + " %0 at 0:12");
        EXPECT_EQ(test.last_instruction().result_count, 0);
        test.builder.block_ends.return_values();
        EXPECT_EQ(test.find_error(), "") << name;
    }
}

TEST(check_instructions, check_divisor_that_is_not_an_integer) {
    for (const auto type : {bytecode_type::f64, bytecode_type::boolean, bytecode_type::address}) {
        built_function test({.parameters = {type}});
        test.set_position();
        test.builder.checks.check_divisor(test.parameter(0));
        test.builder.block_ends.return_values();

        EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (check_divisor): The type must be an integer.");
    }
}

TEST(check_instructions, check_divisor_with_another_type_than_the_operand) {
    built_function test({.parameters = {bytecode_type::i32}});
    test.set_position();
    test.builder.checks.check_divisor(test.parameter(0));
    test.last_instruction().type = bytecode_type::i64;
    test.builder.block_ends.return_values();

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (check_divisor): The operand must have the type of the instruction.");
}

TEST(check_instructions, check_with_each_error) {
    for (size_t index = 0; index < shade::runtime_error_kind_count; ++index) {
        const auto error = static_cast<runtime_error_kind>(index);
        built_function test({.parameters = {bytecode_type::boolean}});
        test.set_position();
        test.builder.checks.check(test.parameter(0), error);

        EXPECT_EQ(test.print_last(), "check %0, " + std::string(shade::get_name(error)) + " at 0:12");
        EXPECT_EQ(test.last_instruction().result_count, 0);
        test.builder.block_ends.return_values();
        EXPECT_EQ(test.find_error(), "");
    }
}

TEST(check_instructions, check_of_a_value_that_is_not_a_bool) {
    built_function test({.parameters = {bytecode_type::i8}});
    test.set_position();
    test.builder.checks.check(test.parameter(0), runtime_error_kind::negative_size);
    test.builder.block_ends.return_values();

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (check): The condition must be a bool.");
}

TEST(check_instructions, position_is_stored) {
    built_function test({.parameters = {bytecode_type::address}});
    test.set_position();
    test.builder.checks.check_null(test.parameter(0));

    ASSERT_EQ(test.function().positions.size(), 1);
    EXPECT_EQ(test.last_instruction().position, shade::position_number{0});
    EXPECT_TRUE((test.function().positions[0] == bytecode_position{.file = shade::file_number{0}, .line = 12}));
}
