//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/targets/native/machine/machine_code.hpp>

#include "generated_code.hpp"

using shade::machine_type;

TEST(program_entry, returns_a_constant) {
    generated_code code([](generated_code &code) {
        const auto value = code.create(machine_type::i32);
        code.code.values.constant(value, 42);
        code.store_result(0, value);
    });

    EXPECT_EQ(code.run({}), std::vector<uint64_t>{42});
    EXPECT_EQ(code.execution.reason, 0);
    EXPECT_EQ(code.execution.stored_stack_pointer, 0);
}

TEST(program_entry, leaves_with_a_reason) {
    generated_code code([](generated_code &code) {
        code.code.functions.leave(code.argument(0, machine_type::i64), code.argument(1, machine_type::i64));
    });

    (void) code.run({3, 0x1234'5678'9ABC'DEF0});

    EXPECT_EQ(code.execution.reason, 3);
    EXPECT_EQ(code.execution.detail, 0x1234'5678'9ABC'DEF0);
    EXPECT_EQ(code.execution.stored_stack_pointer, 0);
}

TEST(program_entry, leaves_from_a_deeper_function) {
    shade::execution_state execution;
    shade::machine_code code(execution);
    const auto inner = code.functions.create_function({});
    const auto outer = code.functions.create_function({});

    (void) code.functions.begin_function(outer);
    code.functions.call(inner, {}, {});
    //only runs if the call returns
    const auto wrong = code.values.create_register(machine_type::i64);
    code.values.constant(wrong, 99);
    code.functions.leave(wrong, wrong);
    code.functions.end_function();

    (void) code.functions.begin_function(inner);
    const auto reason = code.values.create_register(machine_type::i64);
    code.values.constant(reason, 7);
    code.functions.leave(reason, reason);
    code.functions.end_function();

    const auto executable = code.finish();
    executable.run(code.get_address(outer), 0, 0, 0);

    EXPECT_EQ(execution.reason, 7);
}

namespace {
    /// Runs the code that leaves, from C++ that is called by generated code.
    struct nested_call {
        const shade::executable_code *executable = nullptr;
        uint64_t leaving_address = 0;
        int count = 0;
    };

    void call_again(nested_call *call) {
        call->executable->run(call->leaving_address, 0, 0, 0);
        call->count++;
    }
}

TEST(program_entry, only_leaves_the_last_call_from_cpp) {
    shade::execution_state execution;
    shade::machine_code code(execution);
    const auto leaving = code.functions.create_function({});
    const auto outer = code.functions.create_function({.parameters = {machine_type::i64, machine_type::i64}});

    (void) code.functions.begin_function(leaving);
    const auto reason = code.values.create_register(machine_type::i64);
    code.values.constant(reason, 5);
    code.functions.leave(reason, reason);
    code.functions.end_function();

    const auto parameters = code.functions.begin_function(outer);
    const auto address = code.values.create_register(machine_type::i64);
    code.values.constant(address, reinterpret_cast<uint64_t>(&call_again));
    code.functions.call_address(address, {.parameters = {machine_type::i64}}, {parameters[0]}, {});
    const auto finished = code.values.create_register(machine_type::i64);
    code.values.constant(finished, 1);
    code.values.store(parameters[1], 0, finished);
    code.functions.return_values({});
    code.functions.end_function();

    const auto executable = code.finish();
    nested_call call{.executable = &executable, .leaving_address = code.get_address(leaving)};
    uint64_t is_finished = 0;
    executable.run(code.get_address(outer), reinterpret_cast<uint64_t>(&call), reinterpret_cast<uint64_t>(&is_finished), 0);

    EXPECT_EQ(call.count, 1);
    EXPECT_EQ(is_finished, 1);
    EXPECT_EQ(execution.reason, 5);
    EXPECT_EQ(execution.stored_stack_pointer, 0);
}

TEST(program_entry, keeps_the_registers_of_cpp) {
    //so many values at the same time need all registers, also those that belong to C++
    generated_code code([](generated_code &code) {
        std::vector<shade::machine_register> integers;
        std::vector<shade::machine_register> numbers;

        for (size_t index = 0; index < 40; index++) {
            integers.push_back(code.argument(index, machine_type::i64));
            numbers.push_back(code.argument(index, machine_type::f64));
        }

        for (size_t index = 0; index < 40; index++) {
            code.store_result(index, integers[index]);
            code.store_result(index + 40, numbers[index]);
        }

        const auto reason = code.create(machine_type::i64);
        code.code.values.constant(reason, 1);
        code.code.functions.leave(reason, reason);
    });
    std::vector<uint64_t> arguments;
    double sum = 0;

    for (uint64_t index = 0; index < 40; index++) {
        arguments.push_back(index * 3 + 1);
    }

    for (int count = 0; count < 100; count++) {
        const auto results = code.run(arguments, 80);

        for (size_t index = 0; index < 40; index++) {
            ASSERT_EQ(results[index], arguments[index]);
            ASSERT_EQ(results[index + 40], arguments[index]);
        }

        sum += 0.5;
    }

    EXPECT_EQ(sum, 50);
}
