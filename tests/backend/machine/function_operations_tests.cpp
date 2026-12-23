//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <bit>
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include <shared/limits.hpp>

#include <backend/backend_exception.hpp>
#include <backend/machine/machine_code.hpp>

using shade::machine_type;

namespace {
    /// Calls a function that returns its two parameters in the other order.
    std::vector<uint64_t> swap_values(const machine_type first, const machine_type second, const uint64_t first_bits, const uint64_t second_bits) {
        shade::execution_state execution;
        shade::machine_code code(execution);
        const auto swap = code.functions.create_function({.parameters = {first, second}, .results = {second, first}});
        const auto caller = code.functions.create_function({.parameters = {machine_type::i64}});

        const auto memory = code.functions.begin_function(caller);
        const auto first_value = code.values.create_register(first);
        const auto second_value = code.values.create_register(second);
        const auto first_result = code.values.create_register(second);
        const auto second_result = code.values.create_register(first);
        code.values.constant(first_value, first_bits);
        code.values.constant(second_value, second_bits);
        code.functions.call(swap, {first_value, second_value}, {first_result, second_result});
        code.values.store(memory[0], 0, first_result);
        code.values.store(memory[0], 8, second_result);
        code.functions.return_values({});
        code.functions.end_function();

        const auto parameters = code.functions.begin_function(swap);
        code.functions.return_values({parameters[1], parameters[0]});
        code.functions.end_function();

        const auto executable = code.finish();
        std::vector<uint64_t> results(2);
        executable.run(code.get_address(caller), reinterpret_cast<uint64_t>(results.data()), 0, 0);

        return results;
    }

    int64_t subtract_in_cpp(const int64_t left, const int64_t right) {
        return left - right;
    }
}

TEST(function_operations, two_results) {
    const auto number = std::bit_cast<uint64_t>(2.5);

    EXPECT_EQ(swap_values(machine_type::i64, machine_type::i64, 1, 2), (std::vector<uint64_t>{2, 1}));
    EXPECT_EQ(swap_values(machine_type::i64, machine_type::i32, 1, 2), (std::vector<uint64_t>{2, 1}));
    EXPECT_EQ(swap_values(machine_type::f64, machine_type::i64, number, 2), (std::vector<uint64_t>{2, number}));
    EXPECT_EQ(swap_values(machine_type::f64, machine_type::f64, number, 0), (std::vector<uint64_t>{0, number}));
}

TEST(function_operations, maximum_number_of_parameters) {
    //the types take turns, so that every kind is passed on the stack too
    constexpr machine_type types[] = {machine_type::i8, machine_type::f32, machine_type::i64, machine_type::f64, machine_type::i16, machine_type::i32};
    shade::execution_state execution;
    shade::machine_code code(execution);
    shade::machine_signature signature{.parameters = {machine_type::i64}};

    for (size_t index = 1; index < shade::limits::maximum_direct_parameter_count; index++) {
        signature.parameters.push_back(types[index % 6]);
    }

    const auto callee = code.functions.create_function(signature);
    const auto caller = code.functions.create_function({.parameters = {machine_type::i64}});

    auto arguments = code.functions.begin_function(caller);

    for (size_t index = 1; index < signature.parameters.size(); index++) {
        const auto value = code.values.create_register(signature.parameters[index]);
        code.values.constant(value, index + 100);
        arguments.push_back(value);
    }

    code.functions.call(callee, arguments, {});
    code.functions.return_values({});
    code.functions.end_function();

    const auto parameters = code.functions.begin_function(callee);

    for (size_t index = 1; index < parameters.size(); index++) {
        code.values.store(parameters[0], static_cast<int64_t>(index * 8), parameters[index]);
    }

    code.functions.return_values({});
    code.functions.end_function();

    const auto executable = code.finish();
    std::vector<uint64_t> results(signature.parameters.size());
    executable.run(code.get_address(caller), reinterpret_cast<uint64_t>(results.data()), 0, 0);

    for (size_t index = 1; index < results.size(); index++) {
        EXPECT_EQ(results[index], index + 100) << index;
    }
}

TEST(function_operations, calls_a_function_of_cpp) {
    shade::execution_state execution;
    shade::machine_code code(execution);
    const auto function = code.functions.create_function({.parameters = {machine_type::i64, machine_type::i64, machine_type::i64}});
    const auto parameters = code.functions.begin_function(function);
    const auto address = code.values.create_register(machine_type::i64);
    const auto result = code.values.create_register(machine_type::i64);
    code.values.constant(address, reinterpret_cast<uint64_t>(&subtract_in_cpp));
    code.functions.call_address(address, {.parameters = {machine_type::i64, machine_type::i64}, .results = {machine_type::i64}}, {parameters[1], parameters[2]}, {result});
    code.values.store(parameters[0], 0, result);
    code.functions.return_values({});
    code.functions.end_function();

    const auto executable = code.finish();
    int64_t difference = 0;
    executable.run(code.get_address(function), reinterpret_cast<uint64_t>(&difference), 50, 8);

    EXPECT_EQ(difference, 42);
}

TEST(function_operations, too_many_parameters) {
    shade::execution_state execution;
    shade::machine_code code(execution);
    const auto function = code.functions.create_function({.parameters = std::vector(33, machine_type::i64)});

    EXPECT_THROW((void) code.functions.begin_function(function), shade::backend_exception);
}
