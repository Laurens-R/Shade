//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/register_replacements.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <tests/bytecode/built_function.hpp>

using shade::bytecode_type;
using shade::register_number;
using shade::register_replacements;

TEST(register_replacements, new_register_can_be_replaced_as_well) {
    register_replacements replacements(3);
    replacements.add(register_number{2}, register_number{1});
    replacements.add(register_number{1}, register_number{0});

    EXPECT_EQ(replacements.get(register_number{2}), register_number{0});
    EXPECT_EQ(replacements.get(register_number{0}), register_number{0});
    EXPECT_EQ(replacements.get(register_number{7}), register_number{7});
}

TEST(register_replacements, operands_and_arguments) {
    built_function test({.parameters = {bytecode_type::i32, bytecode_type::i32}, .results = {bytecode_type::i32}});
    const auto end = test.builder.add_block({bytecode_type::i32});
    test.builder.integers.add(test.parameter(1), test.parameter(0));
    test.builder.block_ends.jump(end, {test.parameter(1)});

    register_replacements replacements(test.function().register_types.size());
    replacements.add(test.parameter(1), test.parameter(0));
    replacements.apply(test.function());

    for (const auto operand : test.function().operands) {
        EXPECT_EQ(operand, test.parameter(0));
    }
}
