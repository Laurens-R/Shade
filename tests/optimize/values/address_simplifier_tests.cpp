//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_type.hpp>
#include <tests/optimize/values/simplified_value.hpp>

using shade::bytecode_type;

TEST(address_simplifier, offsets_are_added) {
    EXPECT_EQ(simplify_value(bytecode_type::address, bytecode_type::address, [](built_function &test) {
        auto &constants = test.builder.constants;

        return constants.offset_address(constants.offset_address(constants.offset_address(test.parameter(0), 8), 16), 4);
    }), "%2 = offset_address %0, 28\nreturn %2\n");
}

//the header of a text is in front of it
TEST(address_simplifier, offset_back_to_the_start) {
    EXPECT_EQ(simplify_value(bytecode_type::address, bytecode_type::address, [](built_function &test) {
        return test.builder.constants.offset_address(test.builder.constants.offset_address(test.parameter(0), uint64_t{0} - 16), 16);
    }), "return %0\n");
}

TEST(address_simplifier, element_with_a_constant_index) {
    EXPECT_EQ(simplify_value(bytecode_type::address, bytecode_type::address, [](built_function &test) {
        auto &constants = test.builder.constants;

        return constants.element_address(constants.offset_address(test.parameter(0), 8), constants.integer(bytecode_type::i64, 3), 4);
    }), "%2 = offset_address %0, 20\nreturn %2\n");
}

TEST(address_simplifier, element_with_another_index_stays) {
    built_function test({.parameters = {bytecode_type::address, bytecode_type::i64}, .results = {bytecode_type::address}});
    test.builder.block_ends.return_values({test.builder.constants.offset_address(test.builder.constants.element_address(test.parameter(0), test.parameter(1), 4), 4)});
    shade::value_simplifier::run(test.program, test.function(), 0);

    EXPECT_EQ(test.function().blocks[0].instructions[0].operation, shade::opcode::element_address);
    EXPECT_EQ(test.function().blocks[0].instructions[1].fixed_value, 4);
    EXPECT_EQ(test.find_error(), "");
}
