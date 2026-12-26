//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_error_kind.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/repeated/repeated_code.hpp>

using shade::bytecode_type;
using shade::runtime_error_kind;

TEST(known_check_remover, addresses_that_are_never_null) {
    EXPECT_EQ(remove_repetitions({}, [](built_function &test) {
        auto &constants = test.builder.constants;
        test.builder.checks.check_null(constants.slot_address(test.builder.add_slot(8, 8)));
        test.builder.checks.check_null(constants.offset_address(constants.slot_address(test.builder.add_slot(8, 8)), 4));
        test.builder.checks.check_null(constants.function_address(shade::function_number{0}));
    }), "%0 = slot_address 0\n%1 = slot_address 1\n%2 = offset_address %1, 4\n%3 = function_address 0\n");
}

TEST(known_check_remover, constants_that_fit) {
    EXPECT_EQ(remove_repetitions({}, [](built_function &test) {
        auto &builder = test.builder;
        builder.checks.check_bounds(builder.constants.integer(bytecode_type::i64, 3), builder.constants.integer(bytecode_type::i64, 4));
        builder.checks.check_divisor(builder.constants.integer(bytecode_type::i32, 2));
        builder.checks.check(builder.constants.boolean(true), runtime_error_kind::negative_size);
    }), "%0 = constant i64 3\n%1 = constant i64 4\n%2 = constant i32 2\n%3 = constant bool true\n");
}

//these always fail, so the program must still end there
TEST(known_check_remover, checks_that_always_fail_stay) {
    EXPECT_EQ(remove_repetitions({}, [](built_function &test) {
        auto &builder = test.builder;
        const auto four = builder.constants.integer(bytecode_type::i64, 4);
        builder.checks.check_null(builder.constants.address(0));
        builder.checks.check_bounds(four, four);
        builder.checks.check_divisor(builder.constants.integer(bytecode_type::i32, 0));
        builder.checks.check(builder.constants.boolean(false), runtime_error_kind::negative_size);
    }), "%0 = constant i64 4\n%1 = constant address 0\ncheck_null %1 at 0:12\ncheck_bounds %0, %0 at 0:12\n%2 = constant i32 0\ncheck_divisor i32 %2 at 0:12\n%3 = constant bool false\ncheck %3, negative_size at 0:12\n");
}

TEST(known_check_remover, unknown_values_stay) {
    EXPECT_EQ(remove_repetitions({.parameters = {bytecode_type::address, bytecode_type::i64}}, [](built_function &test) {
        test.builder.checks.check_null(test.parameter(0));
        test.builder.checks.check_bounds(test.parameter(1), test.builder.constants.integer(bytecode_type::i64, 4));
        test.builder.checks.check_divisor(test.parameter(1));
    }), "check_null %0 at 0:12\n%2 = constant i64 4\ncheck_bounds %1, %2 at 0:12\ncheck_divisor i64 %1 at 0:12\n");
}
