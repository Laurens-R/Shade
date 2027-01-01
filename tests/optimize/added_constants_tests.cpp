//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstdint>
#include <vector>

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

    const auto add_constants = [&test](shade::bytecode_function &function) {
        added_constants constants(test.program, function);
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

TEST(added_constants, simd_value_with_the_same_elements) {
    built_function test;
    test.builder.block_ends.return_values();

    const auto add_constants = [&test](shade::bytecode_function &function) {
        added_constants constants(test.program, function);
        const auto first = constants.get(bytecode_type::i32x4, 258);
        EXPECT_EQ(constants.get(bytecode_type::i32x4, 258), first);
        constants.get(bytecode_type::f64x4, 0);
        constants.insert();
    };

    expect_optimized(test.program, add_constants, R"(

  block 0:
    %0 = simd_constant i32x4 0
    %1 = simd_constant f64x4 1
    return
)");
    EXPECT_EQ(test.program.simd_rows.rows, (std::vector<std::vector<uint8_t>>{{2, 1, 0, 0, 2, 1, 0, 0, 2, 1, 0, 0, 2, 1, 0, 0}, std::vector<uint8_t>(32)}));
}
