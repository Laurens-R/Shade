//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/added_constants.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/optimized_function.hpp>

using shade::added_constants;
using shade::bytecode_type;

TEST(added_constants, one_register_for_each_type_and_value) {
    built_function test;
    test.builder.block_ends.return_values();

    const auto add_constants = [](shade::bytecode_function &function) {
        added_constants constants(function);
        const auto first = constants.get(bytecode_type::i32, 5);
        EXPECT_EQ(constants.get(bytecode_type::i32, 5), first);
        EXPECT_NE(constants.get(bytecode_type::i64, 5), first);
        EXPECT_NE(constants.get(bytecode_type::i32, 6), first);
        constants.insert();
    };

    expect_optimized(test.program, add_constants, R"(

  block 0:
    %0 = constant i32 5
    %1 = constant i64 5
    %2 = constant i32 6
    return
)");
}
