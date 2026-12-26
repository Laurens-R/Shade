//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <iterator>
#include <vector>

#include <gtest/gtest.h>

#include <shared/limits.hpp>

#include <compiler/backend/backend_exception.hpp>
#include <compiler/backend/targets/native/machine/machine_code.hpp>

using shade::machine_type;

namespace {
    //the types take turns, so that every kind is passed on the stack too
    constexpr machine_type types[] = {machine_type::i8, machine_type::f32, machine_type::i64, machine_type::f64, machine_type::i16, machine_type::i32};

    /// Overwrites the complete slot, and every register that a function can change.
    void fill(void *const address, const int64_t size) {
        std::memset(address, 0x5A, static_cast<size_t>(size));
    }

    /// A function that stores its parameters after the first one, and returns its return address. The first parameter is where they are stored.
    struct return_address_case {
        size_t parameter_count = 1;
        /// They take turns. If all are integers, there can be more parameters than ARM64 has registers. `asmjit` leaves the last ones where the caller has put them.
        std::vector<machine_type> parameter_types;
        /// 0 if the function has no slot, and then no call of its own either.
        uint32_t slot_size = 0;
        /// The parameters must then be somewhere else during the call.
        bool stores_after_call = false;
        /// The address is asked for before everything else, and is needed at the end.
        bool is_first = false;
        /// The caller passes one more integer than the function has parameters.
        bool is_called_with_object = false;
    };

    void add_function_with_return_address(const shade::machine_code &code, const shade::machine_function &function, const return_address_case &properties) {
        const auto parameters = code.functions.begin_function(function);
        const auto address = code.values.create_register(machine_type::i64);
        const auto store_parameters = [&] {
            for (size_t index = 1; index < parameters.size(); index++) {
                code.values.store(parameters[0], static_cast<int64_t>(index * 8), parameters[index]);
            }
        };

        if (properties.is_first) {
            code.functions.return_address(address);
        }

        if (!properties.stores_after_call) {
            store_parameters();
        }

        if (properties.slot_size > 0) {
            const auto slot = code.values.create_register(machine_type::i64);
            const auto size = code.values.create_register(machine_type::i64);
            const auto fill_address = code.values.create_register(machine_type::i64);
            code.values.slot_address(slot, code.functions.create_slot(properties.slot_size, 8));
            code.values.constant(size, properties.slot_size);
            code.values.constant(fill_address, reinterpret_cast<uint64_t>(&fill));
            code.functions.call_address(fill_address, {.parameters = {machine_type::i64, machine_type::i64}}, {slot, size}, {});
        }

        if (properties.stores_after_call) {
            store_parameters();
        }

        if (!properties.is_first) {
            code.functions.return_address(address);
        }

        code.functions.return_values({address});
        code.functions.end_function();
    }

    /// Calls the function from two places. Each return address must be between the start of its call and the label after it, and all parameters must arrive.
    void expect_return_addresses(const return_address_case &properties) {
        shade::execution_state execution;
        shade::machine_code code(execution);
        shade::machine_signature signature{.parameters = {machine_type::i64}, .results = {machine_type::i64}};

        for (size_t index = 1; index < properties.parameter_count; index++) {
            signature.parameters.push_back(properties.parameter_types[index % properties.parameter_types.size()]);
        }

        const auto callee = code.functions.create_function(signature);
        const auto caller = code.functions.create_function({.parameters = {machine_type::i64}});
        const shade::machine_label labels[] = {code.control.create_label(), code.control.create_label(), code.control.create_label()};
        const auto results = code.functions.begin_function(caller)[0];
        const auto callee_address = code.values.create_register(machine_type::i64);
        code.values.code_address(callee_address, callee);
        code.control.place_label(labels[0]);

        for (size_t call = 0; call < 2; call++) {
            std::vector arguments = {results};

            for (size_t index = 1; index < signature.parameters.size(); index++) {
                arguments.push_back(code.values.create_register(signature.parameters[index]));
                code.values.constant(arguments.back(), index + 100 + call);
            }

            const auto address = code.values.create_register(machine_type::i64);

            if (properties.is_called_with_object) {
                auto signature_with_object = signature;
                signature_with_object.parameters.push_back(machine_type::i64);
                arguments.push_back(code.values.create_register(machine_type::i64));
                code.values.constant(arguments.back(), 0x5A5A'5A5A'5A5A'5A5A);
                code.functions.call_address(callee_address, signature_with_object, arguments, {address});
            } else {
                code.functions.call(callee, arguments, {address});
            }

            code.control.place_label(labels[call + 1]);
            code.values.store(results, static_cast<int64_t>((32 + call) * 8), address);
        }

        code.functions.return_values({});
        code.functions.end_function();
        add_function_with_return_address(code, callee, properties);

        const auto executable = code.finish();
        std::vector<uint64_t> values(34);
        executable.run(code.get_address(caller), reinterpret_cast<uint64_t>(values.data()), 0, 0);
        const auto message = std::format("{} parameters, {} types, slot of {}, stored after the call: {}, address first: {}, with an object: {}", properties.parameter_count, properties.parameter_types.size(), properties.slot_size, properties.stores_after_call, properties.is_first, properties.is_called_with_object);

        for (size_t call = 0; call < 2; call++) {
            EXPECT_GT(values[32 + call], code.get_address(labels[call])) << message;
            EXPECT_LE(values[32 + call], code.get_address(labels[call + 1])) << message;
        }

        for (size_t index = 1; index < signature.parameters.size(); index++) {
            EXPECT_EQ(values[index], index + 101) << message << ", parameter " << index;
        }
    }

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
    shade::execution_state execution;
    shade::machine_code code(execution);
    shade::machine_signature signature{.parameters = {machine_type::i64}};

    for (size_t index = 1; index < shade::limits::maximum_machine_parameter_count; index++) {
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

TEST(function_operations, return_address) {
    //the sizes are around what an instruction of ARM64 reaches from the stack pointer
    for (const uint32_t slot_size : {0U, 8U, 3'000U, 4'096U, 32'768U, 480'000U, static_cast<uint32_t>(shade::limits::maximum_slots_size)}) {
        for (size_t parameter_count = 1; parameter_count <= shade::limits::maximum_machine_parameter_count; parameter_count++) {
            for (const bool stores_after_call : {false, true}) {
                for (const bool is_first : {false, true}) {
                    for (const auto &parameter_types : {std::vector(std::begin(types), std::end(types)), std::vector{machine_type::i64}}) {
                        expect_return_addresses({.parameter_count = parameter_count, .parameter_types = parameter_types, .slot_size = slot_size, .stores_after_call = stores_after_call, .is_first = is_first});
                    }
                }
            }
        }
    }
}

TEST(function_operations, function_ignores_an_object) {
    for (size_t parameter_count = 1; parameter_count <= shade::limits::maximum_direct_parameter_count; parameter_count++) {
        for (const auto &parameter_types : {std::vector(std::begin(types), std::end(types)), std::vector{machine_type::i8}, std::vector{machine_type::i64}, std::vector{machine_type::f32}, std::vector{machine_type::f64}}) {
            for (const uint32_t slot_size : {0U, 8U, 32'768U}) {
                expect_return_addresses({.parameter_count = parameter_count, .parameter_types = parameter_types, .slot_size = slot_size, .stores_after_call = true, .is_called_with_object = true});
            }
        }
    }
}
