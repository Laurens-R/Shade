//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <utility>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_printer.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/list_storage.hpp>

#include "built_function.hpp"

using shade::block_number;
using shade::bytecode_type;
using shade::file_number;
using shade::function_number;
using shade::register_number;
using shade::slot_number;

TEST(function_builder, starts_with_the_parameters_of_the_function) {
    const built_function test({.parameters = {bytecode_type::i32, bytecode_type::f64}});

    EXPECT_EQ(test.program.functions[0].blocks.size(), 1);
    EXPECT_EQ(test.builder.get_block(), block_number{0});
    EXPECT_EQ(test.parameter(0), register_number{0});
    EXPECT_EQ(test.parameter(1), register_number{1});
    EXPECT_EQ(test.builder.get_type(test.parameter(1)), bytecode_type::f64);
}

TEST(function_builder, a_new_block_does_not_become_the_current_one) {
    built_function test;
    const auto block = test.builder.add_block({bytecode_type::boolean});

    EXPECT_EQ(block, block_number{1});
    EXPECT_EQ(test.builder.get_block(), block_number{0});
    test.builder.set_block(block);
    EXPECT_EQ(test.builder.get_block(), block);
    EXPECT_EQ(test.builder.get_type(test.builder.get_parameter(block, 0)), bytecode_type::boolean);
}

TEST(function_builder, block_is_ended) {
    built_function test;
    EXPECT_FALSE(test.builder.is_block_ended());
    test.builder.constants.boolean(true);
    EXPECT_FALSE(test.builder.is_block_ended());
    test.builder.block_ends.return_values();
    EXPECT_TRUE(test.builder.is_block_ended());
}

TEST(function_builder, slots_are_numbered) {
    built_function test;
    EXPECT_EQ(test.builder.add_slot(4, 4), slot_number{0});
    EXPECT_EQ(test.builder.add_slot(24, 8), slot_number{1});
    EXPECT_EQ(test.function().slots[1].size, 24);
    EXPECT_EQ(test.function().slots[1].alignment, 8);
}

TEST(function_builder, the_same_position_is_stored_once) {
    built_function test({.parameters = {bytecode_type::i32}});
    test.builder.set_position({.file = file_number{0}, .line = 3});
    test.builder.checks.check_divisor(test.parameter(0));
    test.builder.checks.check_divisor(test.parameter(0));
    EXPECT_EQ(test.function().positions.size(), 1);

    test.builder.set_position({.file = file_number{0}, .line = 4});
    test.builder.checks.check_divisor(test.parameter(0));
    EXPECT_EQ(test.function().positions.size(), 2);
    EXPECT_EQ(test.function().positions[1].line, 4);
}

TEST(function_builder, the_same_signature_is_stored_once) {
    built_function test;
    const auto first = test.builder.add_signature({.parameters = {bytecode_type::i32}});
    const auto with_object = test.builder.add_signature({.parameters = {bytecode_type::i32}, .has_object = true});

    EXPECT_NE(first, with_object);
    EXPECT_EQ(test.builder.add_signature({.parameters = {bytecode_type::i32}}), first);
    EXPECT_EQ(test.builder.add_signature({.parameters = {bytecode_type::i32}, .has_object = true}), with_object);
    EXPECT_EQ(test.program.signatures.size(), 2);
}

TEST(function_builder, functions_can_be_added_while_one_is_filled) {
    built_function test;
    test.program.functions.reserve(1);

    for (size_t index = 0; index < 100; ++index) {
        test.program.functions.push_back({.name = "other"});
    }

    test.builder.block_ends.return_values();
    EXPECT_EQ(test.print_last(), "return");
}

TEST(function_builder, insert_at_an_earlier_place) {
    built_function test({.results = {bytecode_type::i32}});
    auto &builder = test.builder;
    builder.constants.integer(bytecode_type::i32, 1);
    const auto place = builder.get_place();
    const auto two = builder.constants.integer(bytecode_type::i32, 2);
    const auto end = builder.add_block();
    builder.block_ends.jump(end);
    builder.set_block(end);

    builder.insert_at(place, [&] {
        EXPECT_EQ(builder.get_block(), block_number{0});
        builder.constants.integer(bytecode_type::i32, 3);
        EXPECT_EQ(builder.get_place().instruction_index, place.instruction_index + 1);
        builder.constants.integer(bytecode_type::i32, 4);
    });

    //the code continues where it was
    EXPECT_EQ(builder.get_block(), end);
    builder.block_ends.return_values({two});
    EXPECT_EQ(shade::bytecode_printer::print(test.program, function_number{0}), R"(function 0 "test" () -> i32

  block 0:
    %0 = constant i32 1
    %2 = constant i32 3
    %3 = constant i32 4
    %1 = constant i32 2
    jump block 1

  block 1:
    return %1
)");
}

namespace {
    /// Adds code that uses every list of a function.
    void add_code(shade::function_builder &builder, const uint32_t line) {
        const auto next = builder.add_block({bytecode_type::i64});
        const auto slot = builder.constants.slot_address(builder.add_slot(16, 8));
        builder.set_position({.file = file_number{0}, .line = line});
        builder.checks.check_null(slot);
        builder.block_ends.jump(next, {builder.constants.integer(bytecode_type::i64, line)});
        builder.set_block(next);
        builder.memory.store(slot, builder.get_parameter(next, 0));
        builder.block_ends.return_values();
    }
}

TEST(function_builder, memory_of_a_complete_function_is_used_again) {
    shade::bytecode_program program;
    shade::bytecode_program expected;
    shade::list_storage lists;

    for (uint32_t line = 1; line <= 3; ++line) {
        shade::function_builder builder(program, shade::function_builder::add_function(program, "test", {}), &lists);
        const auto &function = program.functions.back();
        //the first function has no list to take yet
        EXPECT_EQ(function.operands.capacity() > 0, line > 1);
        add_code(builder, line);
        builder.finish();
        shade::function_builder expected_builder(expected, shade::function_builder::add_function(expected, "test", {}));
        add_code(expected_builder, line);
        expected_builder.finish();

        EXPECT_EQ(function.operands.capacity(), function.operands.size());
        EXPECT_EQ(function.blocks[1].instructions.capacity(), function.blocks[1].instructions.size());
    }

    EXPECT_EQ(shade::bytecode_printer::print(program), shade::bytecode_printer::print(expected));
}

TEST(function_builder, functions_that_are_filled_at_the_same_time) {
    shade::bytecode_program program;
    shade::bytecode_program expected;
    shade::list_storage lists;

    //the second time, the lists come from the storage
    for (uint32_t line = 1; line <= 3; line += 2) {
        const auto first = shade::function_builder::add_function(program, "first", {});
        shade::function_builder first_builder(program, first, &lists);
        const auto second = shade::function_builder::add_function(program, "second", {});
        shade::function_builder second_builder(program, second, &lists);
        add_code(second_builder, line);
        second_builder.finish();
        add_code(first_builder, line + 1);
        first_builder.finish();

        for (const auto &[name, function_line] : {std::pair{"first", line + 1}, std::pair{"second", line}}) {
            shade::function_builder builder(expected, shade::function_builder::add_function(expected, name, {}));
            add_code(builder, function_line);
        }
    }

    EXPECT_EQ(shade::bytecode_printer::print(program), shade::bytecode_printer::print(expected));
}
