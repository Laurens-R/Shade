//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <array>
#include <string>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>

#include "../built_function.hpp"

using shade::bytecode_type;

namespace {
    constexpr std::array all_types = {
        bytecode_type::i8,
        bytecode_type::i16,
        bytecode_type::i32,
        bytecode_type::i64,
        bytecode_type::f32,
        bytecode_type::f64,
        bytecode_type::boolean,
        bytecode_type::address
    };
}

TEST(memory_instructions, load) {
    for (const auto type : all_types) {
        built_function test({.parameters = {bytecode_type::address}, .results = {type}});
        const auto result = test.builder.memory.load(type, test.parameter(0), 4);

        EXPECT_EQ(test.print_last(), "%1 = load " + std::string(shade::get_name(type)) + " %0, 4");
        EXPECT_EQ(test.last_instruction().fixed_value, 4);
        EXPECT_EQ(test.builder.get_type(result), type);

        test.builder.block_ends.return_values({result});
        EXPECT_EQ(test.find_error(), "");
    }
}

TEST(memory_instructions, store) {
    for (const auto type : all_types) {
        built_function test({.parameters = {bytecode_type::address, type}});
        test.builder.memory.store(test.parameter(0), test.parameter(1), 4);

        EXPECT_EQ(test.print_last(), "store " + std::string(shade::get_name(type)) + " %0, 4, %1");
        EXPECT_EQ(test.last_instruction().fixed_value, 4);
        EXPECT_EQ(test.last_instruction().result_count, 0);

        test.builder.block_ends.return_values({});
        EXPECT_EQ(test.find_error(), "");
    }
}

TEST(memory_instructions, offset_is_zero_by_default) {
    built_function test({.parameters = {bytecode_type::address}});
    const auto value = test.builder.memory.load(bytecode_type::i32, test.parameter(0));
    EXPECT_EQ(test.print_last(), "%1 = load i32 %0, 0");

    test.builder.memory.store(test.parameter(0), value);
    EXPECT_EQ(test.print_last(), "store i32 %0, 0, %1");
}

TEST(memory_instructions, copy_memory) {
    built_function test({.parameters = {bytecode_type::address, bytecode_type::address, bytecode_type::i64}});
    test.builder.memory.copy_memory(test.parameter(0), test.parameter(1), test.parameter(2));

    EXPECT_EQ(test.print_last(), "copy_memory %0, %1, %2");
    EXPECT_EQ(test.last_instruction().result_count, 0);

    test.builder.block_ends.return_values({});
    EXPECT_EQ(test.find_error(), "");
}

TEST(memory_instructions, clear_memory) {
    built_function test({.parameters = {bytecode_type::address, bytecode_type::i64}});
    test.builder.memory.clear_memory(test.parameter(0), test.parameter(1));

    EXPECT_EQ(test.print_last(), "clear_memory %0, %1");
    EXPECT_EQ(test.last_instruction().result_count, 0);

    test.builder.block_ends.return_values({});
    EXPECT_EQ(test.find_error(), "");
}

TEST(memory_instructions, load_from_something_else_than_an_address) {
    built_function test({.parameters = {bytecode_type::i64}});
    test.builder.memory.load(bytecode_type::i32, test.parameter(0));
    test.builder.block_ends.return_values({});

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (load): The first operand must be an address.");
}

TEST(memory_instructions, load_with_another_result_type) {
    built_function test({.parameters = {bytecode_type::address}});
    const auto result = test.builder.memory.load(bytecode_type::i32, test.parameter(0));
    test.function().register_types[shade::get_index(result)] = bytecode_type::f32;
    test.builder.block_ends.return_values({});

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (load): The result must have the type of the instruction.");
}

TEST(memory_instructions, store_to_something_else_than_an_address) {
    built_function test({.parameters = {bytecode_type::i64, bytecode_type::i32}});
    test.builder.memory.store(test.parameter(0), test.parameter(1));
    test.builder.block_ends.return_values({});

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (store): The first operand must be an address.");
}

TEST(memory_instructions, store_with_another_value_type) {
    built_function test({.parameters = {bytecode_type::address, bytecode_type::i32}});
    test.builder.memory.store(test.parameter(0), test.parameter(1));
    test.last_instruction().type = bytecode_type::i64;
    test.builder.block_ends.return_values({});

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (store): The value must have the type of the instruction.");
}

TEST(memory_instructions, copy_memory_with_wrong_types) {
    built_function target_test({.parameters = {bytecode_type::i64, bytecode_type::address, bytecode_type::i64}});
    target_test.builder.memory.copy_memory(target_test.parameter(0), target_test.parameter(1), target_test.parameter(2));
    target_test.builder.block_ends.return_values({});
    EXPECT_EQ(target_test.find_error(), "Block 0, instruction 0 (copy_memory): The first operand must be an address.");

    built_function source_test({.parameters = {bytecode_type::address, bytecode_type::i64, bytecode_type::i64}});
    source_test.builder.memory.copy_memory(source_test.parameter(0), source_test.parameter(1), source_test.parameter(2));
    source_test.builder.block_ends.return_values({});
    EXPECT_EQ(source_test.find_error(), "Block 0, instruction 0 (copy_memory): The source must be an address.");

    built_function size_test({.parameters = {bytecode_type::address, bytecode_type::address, bytecode_type::i32}});
    size_test.builder.memory.copy_memory(size_test.parameter(0), size_test.parameter(1), size_test.parameter(2));
    size_test.builder.block_ends.return_values({});
    EXPECT_EQ(size_test.find_error(), "Block 0, instruction 0 (copy_memory): The size must be an i64.");
}

TEST(memory_instructions, clear_memory_with_wrong_types) {
    built_function target_test({.parameters = {bytecode_type::i64, bytecode_type::i64}});
    target_test.builder.memory.clear_memory(target_test.parameter(0), target_test.parameter(1));
    target_test.builder.block_ends.return_values({});
    EXPECT_EQ(target_test.find_error(), "Block 0, instruction 0 (clear_memory): The first operand must be an address.");

    built_function size_test({.parameters = {bytecode_type::address, bytecode_type::i32}});
    size_test.builder.memory.clear_memory(size_test.parameter(0), size_test.parameter(1));
    size_test.builder.block_ends.return_values({});
    EXPECT_EQ(size_test.find_error(), "Block 0, instruction 0 (clear_memory): The size must be an i64.");
}
