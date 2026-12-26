//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/register_definitions.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/opcode.hpp>
#include <tests/bytecode/built_function.hpp>

using shade::bytecode_type;
using shade::register_definitions;

TEST(register_definitions, instruction_of_a_register) {
    built_function test({.parameters = {bytecode_type::i64}});
    const auto constant = test.builder.constants.boolean(true);
    const register_definitions definitions(test.function());

    EXPECT_EQ(definitions.get(test.parameter(0)), nullptr);
    ASSERT_NE(definitions.get(constant), nullptr);
    EXPECT_EQ(definitions.get(constant)->operation, shade::opcode::constant);
    EXPECT_EQ(definitions.get(shade::register_number{100}), nullptr);
}

TEST(register_definitions, base_address) {
    built_function test({.parameters = {bytecode_type::address, bytecode_type::i64}});
    auto &constants = test.builder.constants;
    const auto slot = constants.slot_address(test.builder.add_slot(16, 8));
    const auto place_in_slot = constants.offset_address(constants.element_address(slot, test.parameter(1), 8), 4);
    const auto place_in_parameter = constants.offset_address(test.parameter(0), 4);
    const register_definitions definitions(test.function());

    EXPECT_EQ(definitions.get_base_address(place_in_slot), slot);
    EXPECT_EQ(definitions.get_base_address(place_in_parameter), test.parameter(0));
}
