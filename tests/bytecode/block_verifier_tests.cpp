//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>

#include "built_function.hpp"

using shade::block_number;
using shade::bytecode_type;
using shade::register_number;

namespace {
    /// A function that jumps from block 0 to block 1, with its parameter as the argument.
    struct function_with_jump {
        built_function test{{.parameters = {bytecode_type::i32}}};

        function_with_jump() {
            const auto end = test.builder.add_block({bytecode_type::i32});
            test.builder.block_ends.jump(end, {test.parameter(0)});
            test.builder.set_block(end);
            test.builder.block_ends.return_values();
        }
    };
}

TEST(block_verifier, correct_jump) {
    const function_with_jump jump;

    EXPECT_EQ(jump.test.find_error(), "");
}

TEST(block_verifier, function_without_blocks) {
    built_function test;
    test.function().blocks.clear();

    EXPECT_EQ(test.find_error(), "The function has no blocks.");
}

TEST(block_verifier, function_with_too_many_results) {
    built_function test({.parameters = {}, .results = {bytecode_type::i8, bytecode_type::i8, bytecode_type::i8}});
    test.builder.block_ends.return_values();

    EXPECT_EQ(test.find_error(), "The function has more than two results.");
}

TEST(block_verifier, first_block_has_another_number_of_parameters) {
    built_function test({.parameters = {bytecode_type::i32}});
    test.builder.block_ends.return_values();
    test.function().signature.parameters.push_back(bytecode_type::i32);

    EXPECT_EQ(test.find_error(), "Block 0: The number of parameters is not that of the function.");
}

TEST(block_verifier, first_block_has_other_types_of_parameters) {
    built_function test({.parameters = {bytecode_type::i32}});
    test.builder.block_ends.return_values();
    test.function().signature.parameters[0] = bytecode_type::i64;

    EXPECT_EQ(test.find_error(), "Block 0: The parameters must have the types of the parameters of the function.");
}

TEST(block_verifier, object_parameter) {
    built_function test({.parameters = {bytecode_type::i32}, .has_object = true});
    test.builder.block_ends.return_values();
    EXPECT_EQ(test.find_error(), "");
    EXPECT_EQ(test.builder.get_type(test.parameter(1)), bytecode_type::address);

    test.function().register_types[1] = bytecode_type::i64;
    EXPECT_EQ(test.find_error(), "Block 0: The parameters must have the types of the parameters of the function.");

    test.function().register_types[1] = bytecode_type::address;
    test.function().signature.has_object = false;
    EXPECT_EQ(test.find_error(), "Block 0: The number of parameters is not that of the function.");
}

TEST(block_verifier, parameter_without_register) {
    function_with_jump jump;
    jump.test.function().blocks[1].parameters[0] = register_number{2};

    EXPECT_EQ(jump.test.find_error(), "Block 1: A parameter refers to a register that does not exist.");
}

TEST(block_verifier, block_without_instructions) {
    built_function test;
    const auto end = test.builder.add_block();
    test.builder.block_ends.jump(end);

    EXPECT_EQ(test.find_error(), "Block 1: The block has no instructions.");
}

TEST(block_verifier, block_without_end) {
    built_function test;
    const auto end = test.builder.add_block();
    test.builder.block_ends.jump(end);
    test.builder.set_block(end);
    test.builder.constants.boolean(true);

    EXPECT_EQ(test.find_error(), "Block 1: The last instruction does not end the block.");
}

TEST(block_verifier, block_with_two_ends) {
    built_function test;
    test.builder.constants.boolean(true);
    test.builder.block_ends.return_values();
    test.builder.block_ends.return_values();

    EXPECT_EQ(test.find_error(), "Block 0, instruction 1 (return): Only the last instruction can end the block.");
}

TEST(block_verifier, targets_outside_the_list) {
    function_with_jump jump;
    jump.test.function().targets.clear();

    EXPECT_EQ(jump.test.find_error(), "Block 0, instruction 0 (jump): The instruction refers to a target that does not exist.");
}

TEST(block_verifier, second_target_outside_the_list) {
    built_function test({.parameters = {bytecode_type::boolean}});
    const auto end = test.builder.add_block();
    test.builder.block_ends.branch(test.parameter(0), {.block = end, .arguments = {}}, {.block = end, .arguments = {}});
    test.builder.set_block(end);
    test.builder.block_ends.return_values();
    EXPECT_EQ(test.find_error(), "");

    test.function().targets.pop_back();
    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (branch): The instruction refers to a target that does not exist.");
}

TEST(block_verifier, target_block_does_not_exist) {
    function_with_jump jump;
    jump.test.function().targets[0].block = block_number{2};

    EXPECT_EQ(jump.test.find_error(), "Block 0, instruction 0 (jump): Block 2 does not exist.");
}

TEST(block_verifier, target_is_the_first_block) {
    function_with_jump jump;
    jump.test.function().targets[0].block = block_number{0};

    EXPECT_EQ(jump.test.find_error(), "Block 0, instruction 0 (jump): An instruction cannot continue with the first block.");
}

TEST(block_verifier, arguments_outside_the_list) {
    function_with_jump jump;
    jump.test.function().targets[0].argument_count = 2;

    EXPECT_EQ(jump.test.find_error(), "Block 0, instruction 0 (jump): The arguments are outside the list of operands.");
}

TEST(block_verifier, argument_without_register) {
    function_with_jump jump;
    jump.test.function().operands[0] = register_number{2};

    EXPECT_EQ(jump.test.find_error(), "Block 0, instruction 0 (jump): An argument refers to a register that does not exist.");
}

TEST(block_verifier, another_number_of_arguments) {
    function_with_jump jump;
    jump.test.function().targets[0].argument_count = 0;

    EXPECT_EQ(jump.test.find_error(), "Block 0, instruction 0 (jump): The number of arguments is not the number of parameters of block 1.");
}

TEST(block_verifier, argument_with_another_type) {
    built_function test({.parameters = {bytecode_type::boolean, bytecode_type::i64}});
    const auto other = test.builder.add_block();
    const auto end = test.builder.add_block({bytecode_type::i32});
    test.builder.block_ends.branch(test.parameter(0), {.block = other, .arguments = {}}, {.block = end, .arguments = {test.parameter(1)}});

    for (const auto block : {other, end}) {
        test.builder.set_block(block);
        test.builder.block_ends.return_values();
    }

    EXPECT_EQ(test.find_error(), "Block 0, instruction 0 (branch): The arguments must have the types of the parameters of block 2.");
}
