//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <bit>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>

#include "../built_function.hpp"

using shade::bytecode_type;

TEST(constant_instructions, integers) {
    struct integer_case {
        bytecode_type type;
        uint64_t value;
        uint64_t stored_bits;
        std::string text;
    };

    const std::vector<integer_case> cases = {
        {bytecode_type::i8, 255, 0xFF, "%0 = constant i8 -1"},
        {bytecode_type::i8, 0x1FF, 0xFF, "%0 = constant i8 -1"},
        {bytecode_type::i8, 0x100, 0, "%0 = constant i8 0"},
        {bytecode_type::i16, static_cast<uint64_t>(-2), 0xFFFE, "%0 = constant i16 -2"},
        {bytecode_type::i32, 5, 5, "%0 = constant i32 5"},
        {bytecode_type::i32, static_cast<uint64_t>(-1), 0xFFFFFFFF, "%0 = constant i32 -1"},
        {bytecode_type::i64, static_cast<uint64_t>(-1), 0xFFFFFFFFFFFFFFFF, "%0 = constant i64 -1"}
    };

    for (const auto &[type, value, stored_bits, text] : cases) {
        built_function test({.results = {type}});
        const auto result = test.builder.constants.integer(type, value);

        EXPECT_EQ(test.print_last(), text);
        EXPECT_EQ(test.last_instruction().fixed_value, stored_bits) << text;
        EXPECT_EQ(test.builder.get_type(result), type) << text;

        test.builder.block_ends.return_values({result});
        EXPECT_EQ(test.find_error(), "") << text;
    }
}

TEST(constant_instructions, floating_point_f32) {
    built_function test({.results = {bytecode_type::f32}});
    const auto result = test.builder.constants.floating_point(bytecode_type::f32, -1.5);

    EXPECT_EQ(test.print_last(), "%0 = constant f32 -1.5");
    EXPECT_EQ(test.last_instruction().fixed_value, std::bit_cast<uint32_t>(-1.5f));
    EXPECT_EQ(test.builder.get_type(result), bytecode_type::f32);

    test.builder.block_ends.return_values({result});
    EXPECT_EQ(test.find_error(), "");
}

TEST(constant_instructions, floating_point_f32_is_rounded) {
    built_function test;
    test.builder.constants.floating_point(bytecode_type::f32, 0.1);

    EXPECT_EQ(test.last_instruction().fixed_value, std::bit_cast<uint32_t>(0.1f));
}

TEST(constant_instructions, floating_point_f64) {
    built_function test({.results = {bytecode_type::f64}});
    const auto result = test.builder.constants.floating_point(bytecode_type::f64, 1.5);

    EXPECT_EQ(test.print_last(), "%0 = constant f64 1.5");
    EXPECT_EQ(test.last_instruction().fixed_value, std::bit_cast<uint64_t>(1.5));
    EXPECT_EQ(test.builder.get_type(result), bytecode_type::f64);

    test.builder.block_ends.return_values({result});
    EXPECT_EQ(test.find_error(), "");
}

TEST(constant_instructions, booleans) {
    built_function test({.results = {bytecode_type::boolean}});
    const auto true_value = test.builder.constants.boolean(true);
    EXPECT_EQ(test.print_last(), "%0 = constant bool true");
    EXPECT_EQ(test.last_instruction().fixed_value, 1);
    EXPECT_EQ(test.builder.get_type(true_value), bytecode_type::boolean);

    test.builder.constants.boolean(false);
    EXPECT_EQ(test.print_last(), "%1 = constant bool false");
    EXPECT_EQ(test.last_instruction().fixed_value, 0);

    test.builder.block_ends.return_values({true_value});
    EXPECT_EQ(test.find_error(), "");
}

TEST(constant_instructions, raw_addresses) {
    built_function test({.results = {bytecode_type::address}});
    const auto null = test.builder.constants.address(0);
    EXPECT_EQ(test.print_last(), "%0 = constant address 0");
    EXPECT_EQ(test.builder.get_type(null), bytecode_type::address);

    test.builder.constants.address(0xFFFFFFFFFFFFFFFF);
    EXPECT_EQ(test.print_last(), "%1 = constant address 18446744073709551615");
    EXPECT_EQ(test.last_instruction().fixed_value, 0xFFFFFFFFFFFFFFFF);

    test.builder.block_ends.return_values({null});
    EXPECT_EQ(test.find_error(), "");
}

TEST(constant_instructions, addresses_of_parts_of_the_program) {
    built_function test;
    test.program.module_variables.push_back({.path = "first", .size = 4, .alignment = 4});
    test.program.module_variables.push_back({.path = "second", .size = 4, .alignment = 4});
    test.program.constant_data = {"a", "b", "c"};
    test.builder.add_slot(8, 8);
    const auto slot = test.builder.add_slot(4, 4);

    const auto slot_address = test.builder.constants.slot_address(slot);
    EXPECT_EQ(test.print_last(), "%0 = slot_address 1");
    EXPECT_EQ(test.builder.get_type(slot_address), bytecode_type::address);

    const auto variable_address = test.builder.constants.variable_address(shade::variable_number{1});
    EXPECT_EQ(test.print_last(), "%1 = variable_address 1");
    EXPECT_EQ(test.builder.get_type(variable_address), bytecode_type::address);

    const auto data_address = test.builder.constants.data_address(shade::data_number{2});
    EXPECT_EQ(test.print_last(), "%2 = data_address 2");
    EXPECT_EQ(test.builder.get_type(data_address), bytecode_type::address);

    const auto function_address = test.builder.constants.function_address(shade::function_number{0});
    EXPECT_EQ(test.print_last(), "%3 = function_address 0");
    EXPECT_EQ(test.builder.get_type(function_address), bytecode_type::address);

    test.builder.block_ends.return_values({});
    EXPECT_EQ(test.find_error(), "");
}

TEST(constant_instructions, offset_address) {
    built_function test({.parameters = {bytecode_type::address}, .results = {bytecode_type::address}});
    const auto result = test.builder.constants.offset_address(test.parameter(0), 8);

    EXPECT_EQ(test.print_last(), "%1 = offset_address %0, 8");
    EXPECT_EQ(test.last_instruction().fixed_value, 8);
    EXPECT_EQ(test.builder.get_type(result), bytecode_type::address);

    test.builder.block_ends.return_values({result});
    EXPECT_EQ(test.find_error(), "");
}

TEST(constant_instructions, element_address) {
    built_function test({.parameters = {bytecode_type::address, bytecode_type::i64}, .results = {bytecode_type::address}});
    const auto result = test.builder.constants.element_address(test.parameter(0), test.parameter(1), 12);

    EXPECT_EQ(test.print_last(), "%2 = element_address %0, %1, 12");
    EXPECT_EQ(test.last_instruction().fixed_value, 12);
    EXPECT_EQ(test.builder.get_type(result), bytecode_type::address);

    test.builder.block_ends.return_values({result});
    EXPECT_EQ(test.find_error(), "");
}

TEST(constant_instructions, constant_with_another_result_type) {
    built_function test;
    const auto result = test.builder.constants.integer(bytecode_type::i32, 5);
    test.function().register_types[shade::get_index(result)] = bytecode_type::i64;
    test.builder.block_ends.return_values({});

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (constant): The result must have the type of the instruction.");
}

TEST(constant_instructions, boolean_with_another_value) {
    built_function test;
    test.builder.constants.boolean(true);
    test.last_instruction().fixed_value = 2;
    test.builder.block_ends.return_values({});

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (constant): The value of a bool must be 0 or 1.");
}

TEST(constant_instructions, base_is_not_an_address) {
    built_function offset_test({.parameters = {bytecode_type::i64}});
    offset_test.builder.constants.offset_address(offset_test.parameter(0), 8);
    offset_test.builder.block_ends.return_values({});
    EXPECT_EQ(offset_test.find_error(), "Block 0, instruction 0 (offset_address): The first operand must be an address.");

    built_function element_test({.parameters = {bytecode_type::i64, bytecode_type::i64}});
    element_test.builder.constants.element_address(element_test.parameter(0), element_test.parameter(1), 8);
    element_test.builder.block_ends.return_values({});
    EXPECT_EQ(element_test.find_error(), "Block 0, instruction 0 (element_address): The first operand must be an address.");
}

TEST(constant_instructions, index_is_not_an_i64) {
    for (const auto type : {bytecode_type::i32, bytecode_type::address}) {
        built_function test({.parameters = {bytecode_type::address, type}});
        test.builder.constants.element_address(test.parameter(0), test.parameter(1), 8);
        test.builder.block_ends.return_values({});

        EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (element_address): The index must be an i64.");
    }
}

TEST(constant_instructions, result_is_not_an_address) {
    using add_instruction = shade::register_number (*)(built_function &);

    const std::vector<std::pair<add_instruction, std::string>> cases = {
        {[](built_function &test) {
            return test.builder.constants.slot_address(shade::slot_number{0});
        }, "slot_address"},
        {[](built_function &test) {
            return test.builder.constants.variable_address(shade::variable_number{0});
        }, "variable_address"},
        {[](built_function &test) {
            return test.builder.constants.data_address(shade::data_number{0});
        }, "data_address"},
        {[](built_function &test) {
            return test.builder.constants.function_address(shade::function_number{0});
        }, "function_address"},
        {[](built_function &test) {
            return test.builder.constants.offset_address(test.parameter(0), 8);
        }, "offset_address"},
        {[](built_function &test) {
            return test.builder.constants.element_address(test.parameter(0), test.parameter(1), 8);
        }, "element_address"}
    };

    for (const auto &[add, name] : cases) {
        built_function test({.parameters = {bytecode_type::address, bytecode_type::i64}});
        test.program.module_variables.push_back({.path = "variable", .size = 4, .alignment = 4});
        test.program.constant_data.emplace_back("text");
        test.builder.add_slot(4, 4);

        const auto result = add(test);
        test.function().register_types[shade::get_index(result)] = bytecode_type::i64;
        test.builder.block_ends.return_values({});

        EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (" + name + "): The result must be an address.");
    }
}

TEST(constant_instructions, value_with_bits_outside_its_type) {
    built_function test;
    test.builder.constants.integer(bytecode_type::i8, 255);
    test.last_instruction().fixed_value = 256;
    test.builder.block_ends.return_values({});

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (constant): The value has bits outside its type.");
}
