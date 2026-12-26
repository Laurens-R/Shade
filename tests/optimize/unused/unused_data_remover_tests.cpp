//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/unused/unused_data_remover.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <tests/bytecode/built_function.hpp>

using shade::bytecode_type;

TEST(unused_data_remover, texts_and_signatures) {
    built_function test({.parameters = {bytecode_type::address}});
    test.set_position();
    test.program.constant_data = {"unused", "first", "also unused", "second"};
    test.program.signatures = {{.results = {bytecode_type::i32}}, {}};
    test.builder.constants.data_address(shade::data_number{3});
    test.builder.constants.data_address(shade::data_number{1});
    test.builder.calls.call_address(test.parameter(0), shade::signature_number{1}, {});
    test.builder.block_ends.return_values();

    shade::unused_data_remover::run(test.program);

    EXPECT_EQ(test.program.constant_data, (std::vector<std::string>{"first", "second"}));
    EXPECT_EQ(test.program.signatures, (std::vector<shade::function_signature>{{}}));
    EXPECT_EQ(test.function().blocks[0].instructions[0].reference, 1);
    EXPECT_EQ(test.function().blocks[0].instructions[1].reference, 0);
    EXPECT_EQ(test.function().blocks[0].instructions[2].reference, 0);
    EXPECT_EQ(test.find_error(), "");
}
