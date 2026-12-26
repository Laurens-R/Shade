//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_type.hpp>
#include <tests/optimize/values/simplified_value.hpp>

using shade::bytecode_type;

TEST(select_simplifier, constant_condition) {
    for (const bool condition : {true, false}) {
        EXPECT_EQ(simplify_value(bytecode_type::f64, bytecode_type::f64, [condition](built_function &test) {
            return test.builder.comparisons.select(test.builder.constants.boolean(condition), test.parameter(0), test.parameter(1));
        }), condition ? "return %0\n" : "return %1\n");
    }
}

//the comparison becomes a constant first
TEST(select_simplifier, condition_that_can_be_calculated) {
    EXPECT_EQ(simplify_value(bytecode_type::i32, bytecode_type::i32, [](built_function &test) {
        auto &builder = test.builder;
        const auto is_less = builder.comparisons.less_signed(builder.constants.integer(bytecode_type::i32, 3), builder.constants.integer(bytecode_type::i32, 9));

        return builder.comparisons.select(is_less, test.parameter(1), test.parameter(0));
    }), "return %1\n");
}

//the values are only equal after the addition has been simplified
TEST(select_simplifier, equal_values) {
    EXPECT_EQ(simplify_value(bytecode_type::i32, bytecode_type::i32, [](built_function &test) {
        auto &builder = test.builder;
        const auto sum = builder.integers.add(test.parameter(0), builder.constants.integer(bytecode_type::i32, 0));

        return builder.comparisons.select(builder.comparisons.equal(test.parameter(0), test.parameter(1)), sum, test.parameter(0));
    }), "return %0\n");
}

TEST(select_simplifier, unknown_choice_stays) {
    EXPECT_EQ(simplify_value(bytecode_type::i32, bytecode_type::i32, [](built_function &test) {
        return test.builder.comparisons.select(test.builder.comparisons.equal(test.parameter(0), test.parameter(1)), test.parameter(0), test.parameter(1));
    }), "%2 = equal i32 %0, %1\n%3 = select i32 %2, %0, %1\nreturn %3\n");
}
