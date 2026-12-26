//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <functional>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_function.hpp>
#include <shared/limits.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/repeated/repeated_code.hpp>

using shade::bytecode_type;
using shade::register_number;

namespace {
    const shade::function_signature two_addresses = {.parameters = {bytecode_type::address, bytecode_type::address, bytecode_type::i64}};

    /// Whether a second `load` of 8 bytes at the address uses the value of the first one, with something in between.
    bool is_reused(const std::function<register_number(built_function &)> &create_address, const std::function<void(built_function &, register_number)> &add_code) {
        const auto text = remove_repetitions(two_addresses, [&](built_function &test) {
            const auto address = create_address(test);
            test.builder.memory.load(bytecode_type::i64, address);
            add_code(test, address);
            test.builder.memory.load(bytecode_type::i64, address);
            test.builder.integers.negate(test.parameter(2));
        });

        const size_t first = text.find("load i64");

        return text.find("load i64", first + 1) == std::string::npos;
    }

    register_number get_parameter(const built_function &test) {
        return test.parameter(0);
    }

    register_number create_slot(built_function &test) {
        return test.builder.constants.slot_address(test.builder.add_slot(64, 8));
    }
}

TEST(load_reuser, stored_value) {
    EXPECT_EQ(remove_repetitions(two_addresses, [](built_function &test) {
        test.builder.memory.store(test.parameter(0), test.parameter(2), 8);
        const auto value = test.builder.memory.load(bytecode_type::i64, test.builder.constants.offset_address(test.parameter(0), 8));
        test.builder.memory.store(test.parameter(1), value);
    }), "store i64 %0, 8, %2\n%3 = offset_address %0, 8\nstore i64 %1, 0, %2\n");
}

TEST(load_reuser, value_of_another_type_is_not_used) {
    EXPECT_EQ(remove_repetitions(two_addresses, [](built_function &test) {
        test.builder.memory.store(test.parameter(0), test.parameter(2));
        test.builder.memory.load(bytecode_type::f64, test.parameter(0));
        test.builder.memory.load(bytecode_type::i32, test.parameter(0));
    }), "store i64 %0, 0, %2\n%3 = load f64 %0, 0\n%4 = load i32 %0, 0\n");
}

TEST(load_reuser, nothing_that_can_write_there) {
    EXPECT_TRUE(is_reused(get_parameter, [](built_function &, register_number) {}));

    //next to it
    EXPECT_TRUE(is_reused(get_parameter, [](built_function &test, const register_number address) {
        test.builder.memory.store(address, test.parameter(2), 8);
        test.builder.memory.store(address, test.parameter(2), uint64_t{0} - 8);
    }));

    EXPECT_TRUE(is_reused(get_parameter, [](built_function &test, const register_number address) {
        test.builder.checks.check_null(address);
        test.builder.calls.call_runtime(shade::runtime_function::get_character, {address, test.parameter(2), test.parameter(2)});
    }));

    //another slot, also with an unknown index
    EXPECT_TRUE(is_reused(create_slot, [](built_function &test, register_number) {
        const auto other = create_slot(test);
        test.builder.memory.store(test.builder.constants.element_address(other, test.parameter(2), 8), test.parameter(2));
        test.builder.memory.clear_memory(other, test.parameter(2));
    }));
}

TEST(load_reuser, something_that_can_write_there) {
    const auto expect_not_reused = [](const std::function<void(built_function &, register_number)> &add_code) {
        EXPECT_FALSE(is_reused(get_parameter, add_code));
    };

    expect_not_reused([](built_function &test, register_number) { test.builder.memory.store(test.parameter(1), test.parameter(2)); });
    expect_not_reused([](built_function &test, const register_number address) { test.builder.memory.store(address, test.builder.constants.integer(bytecode_type::i8, 1), 7); });
    expect_not_reused([](built_function &test, register_number) { test.builder.calls.call_runtime(shade::runtime_function::free_block, {test.parameter(1)}); });
    expect_not_reused([](built_function &test, const register_number address) { test.builder.memory.clear_memory(address, test.parameter(2)); });
    expect_not_reused([](built_function &test, const register_number address) { test.builder.memory.copy_memory(address, test.parameter(1), test.parameter(2)); });
    expect_not_reused([](built_function &test, const register_number address) { test.builder.memory.store(test.builder.constants.element_address(address, test.parameter(2), 8), test.parameter(2)); });
    //the parameter can be the address of the slot
    expect_not_reused([](built_function &test, register_number) { test.builder.memory.store(create_slot(test), test.parameter(2)); });
}

TEST(load_reuser, element_with_an_unknown_index) {
    const auto create_element = [](built_function &test) {
        return test.builder.constants.element_address(test.parameter(0), test.parameter(2), 8);
    };

    EXPECT_TRUE(is_reused(create_element, [](built_function &, register_number) {}));
    //any other place of the same address can be this element
    EXPECT_FALSE(is_reused(create_element, [](built_function &test, register_number) { test.builder.memory.store(test.parameter(0), test.parameter(2), 128); }));
}

TEST(load_reuser, not_from_another_block) {
    built_function test({.parameters = {bytecode_type::address}, .results = {bytecode_type::i64}});
    const auto next = test.builder.add_block();
    test.builder.memory.load(bytecode_type::i64, test.parameter(0));
    test.builder.block_ends.jump(next);
    test.builder.set_block(next);
    test.builder.block_ends.return_values({test.builder.memory.load(bytecode_type::i64, test.parameter(0))});
    shade::repetition_remover::run(test.function());

    EXPECT_EQ(test.function().blocks[1].instructions.size(), 2);
}

TEST(load_reuser, only_the_last_values_are_remembered) {
    for (const size_t count : {shade::limits::maximum_remembered_values - 1, shade::limits::maximum_remembered_values}) {
        EXPECT_EQ(is_reused(get_parameter, [count](built_function &test, const register_number address) {
            for (size_t index = 1; index <= count; ++index) {
                test.builder.memory.store(address, test.parameter(2), index * 8);
            }
        }), count < shade::limits::maximum_remembered_values);
    }
}
