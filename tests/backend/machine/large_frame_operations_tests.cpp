//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/targets/native/machine/c_call_signature.hpp>
#include <shared/limits.hpp>
#include <tests/c_library/test_library.h>

#include "generated_code.hpp"

using shade::machine_type;

namespace {
    constexpr machine_type types[] = {machine_type::i64, machine_type::f32, machine_type::i32, machine_type::f64, machine_type::i8, machine_type::i16};

    /// Sizes for which the places after the slot are just before and after what an instruction of ARM64 reaches: 4095 times 1, 2, 4 and 8 bytes. The largest one is that of the limit.
    std::vector<uint32_t> get_slot_sizes() {
        std::vector<uint32_t> sizes = {8, 65'536, 480'000, 524'288};

        for (const uint32_t reach : {4096U, 8192U, 16'384U, 32'768U}) {
            for (uint32_t distance = 0; distance <= 720; distance += 48) {
                sizes.push_back(reach - distance);
                sizes.push_back(reach + 8 - distance);
            }

            sizes.push_back(reach + 48);
        }

        for (const uint32_t distance : {0U, 8U, 16U, 4096U, 4104U}) {
            sizes.push_back(static_cast<uint32_t>(shade::limits::maximum_slots_size) - distance);
        }

        return sizes;
    }

    /// Overwrites the complete slot, and every register that a function can change.
    void fill(void *const address, const int64_t size) {
        std::memset(address, 0x5A, static_cast<size_t>(size));
    }

    /// The bits that the function must return for the value at this index.
    uint64_t get_bits(const size_t index, const machine_type type) {
        const uint64_t bits = 0x0102'0304'0506'0708 * (index % 100 + 1);
        const auto count = shade::get_bit_count(type);

        return count == 64 ? bits : bits & ((uint64_t{1} << count) - 1);
    }

    void call_fill(const shade::machine_code &code, const shade::machine_register slot, const uint32_t size) {
        const auto function = code.values.create_register(machine_type::i64);
        const auto length = code.values.create_register(machine_type::i64);
        code.values.constant(function, reinterpret_cast<uint64_t>(&fill));
        code.values.constant(length, size);
        code.functions.call_address(function, {.parameters = {machine_type::i64, machine_type::i64}}, {slot, length}, {});
    }
}

TEST(large_frame_operations, more_values_than_registers) {
    constexpr size_t value_count = 90;

    for (const auto size : get_slot_sizes()) {
        generated_code code([size](const generated_code &generated) {
            const auto &values = generated.code.values;
            std::vector<shade::machine_register> registers;
            const auto slot = generated.create(machine_type::i64);
            values.slot_address(slot, generated.code.functions.create_slot(size, 8));

            for (size_t index = 0; index < value_count; index++) {
                registers.push_back(generated.argument(index, types[index % 6]));
            }

            call_fill(generated.code, slot, size);

            for (size_t index = 0; index < value_count; index++) {
                generated.store_result(index, registers[index]);
            }

            //both ends of the slot can be read
            const auto part = generated.create(machine_type::i64);
            values.load(part, slot, 0);
            generated.store_result(value_count, part);
            values.load(part, slot, size - 8);
            generated.store_result(value_count + 1, part);
        });

        std::vector<uint64_t> arguments;
        std::vector<uint64_t> expected;

        for (size_t index = 0; index < value_count; index++) {
            arguments.push_back(get_bits(index, machine_type::i64));
            expected.push_back(get_bits(index, types[index % 6]));
        }

        expected.append_range(std::vector<uint64_t>(2, 0x5A5A'5A5A'5A5A'5A5A));
        EXPECT_EQ(code.run(arguments, value_count + 2), expected) << size;
    }
}

TEST(large_frame_operations, parameters_on_the_stack) {
    //some are used after the call, so they need another place, and all others are read before it
    for (const auto size : get_slot_sizes()) {
        for (const bool is_used_after_call : {false, true}) {
            shade::execution_state execution;
            shade::machine_code code(execution);
            shade::machine_signature signature{.parameters = {machine_type::i64}, .results = {machine_type::i64, machine_type::f64}};

            for (size_t index = 1; index < shade::limits::maximum_machine_parameter_count; index++) {
                signature.parameters.push_back(types[index % 6]);
            }

            const auto callee = code.functions.create_function(signature);
            const auto caller = code.functions.create_function({.parameters = {machine_type::i64}});
            auto arguments = code.functions.begin_function(caller);

            for (size_t index = 1; index < signature.parameters.size(); index++) {
                const auto value = code.values.create_register(signature.parameters[index]);
                code.values.constant(value, get_bits(index, signature.parameters[index]));
                arguments.push_back(value);
            }

            //the caller has a large frame as well
            const auto caller_slot = code.values.create_register(machine_type::i64);
            code.values.slot_address(caller_slot, code.functions.create_slot(size, 8));
            call_fill(code, caller_slot, size);
            const auto integer = code.values.create_register(machine_type::i64);
            const auto number = code.values.create_register(machine_type::f64);
            code.functions.call(callee, arguments, {integer, number});
            code.values.store(arguments[0], 32 * 8, integer);
            code.values.store(arguments[0], 33 * 8, number);
            code.functions.return_values({});
            code.functions.end_function();

            const auto parameters = code.functions.begin_function(callee);
            const auto slot = code.values.create_register(machine_type::i64);
            code.values.slot_address(slot, code.functions.create_slot(size, 8));
            const auto store_all = [&] {
                for (size_t index = 1; index < parameters.size(); index++) {
                    code.values.store(parameters[0], static_cast<int64_t>(index * 8), parameters[index]);
                }
            };

            if (!is_used_after_call) {
                store_all();
            }

            call_fill(code, slot, size);

            if (is_used_after_call) {
                store_all();
            }

            const auto first_result = code.values.create_register(machine_type::i64);
            const auto second_result = code.values.create_register(machine_type::f64);
            code.values.constant(first_result, 11);
            code.values.constant(second_result, 22);
            code.functions.return_values({first_result, second_result});
            code.functions.end_function();

            const auto executable = code.finish();
            std::vector<uint64_t> results(34);
            executable.run(code.get_address(caller), reinterpret_cast<uint64_t>(results.data()), 0, 0);
            std::vector<uint64_t> expected = {0};

            for (size_t index = 1; index < parameters.size(); index++) {
                expected.push_back(get_bits(index, signature.parameters[index]));
            }

            expected.append_range(std::vector<uint64_t>{11, 22});
            EXPECT_EQ(results, expected) << size;
        }
    }
}

TEST(large_frame_operations, call_of_c) {
    constexpr size_t value_count = 20;

    for (const auto size : get_slot_sizes()) {
        std::vector<double> output(value_count);
        std::string kinds;
        generated_code code([size](const generated_code &generated) {
            shade::c_call_signature signature{.parameters = {{.type = machine_type::i64}, {.type = machine_type::i64}}, .result = {}, .first_variable_argument = 2};
            std::vector<shade::machine_register> values = {generated.argument(0, machine_type::i64), generated.argument(1, machine_type::i64)};

            for (size_t index = 0; index < value_count; index++) {
                signature.parameters.push_back({.type = index % 2 == 0 ? machine_type::f64 : machine_type::i32});
                values.push_back(generated.argument(index + 2, signature.parameters.back().type));
            }

            const auto slot = generated.create(machine_type::i64);
            generated.code.values.slot_address(slot, generated.code.functions.create_slot(size, 8));
            call_fill(generated.code, slot, size);
            const auto function = generated.create(machine_type::i64);
            generated.code.values.constant(function, reinterpret_cast<uint64_t>(&store_variable));
            generated.code.c_calls.call_c(function, signature, values, std::nullopt);
            //the values are needed after the call as well
            generated.store_result(0, values[2]);
            generated.store_result(1, values.back());
        });

        std::vector<uint64_t> arguments = {reinterpret_cast<uint64_t>(output.data()), 0};
        std::vector<double> expected;

        for (size_t index = 0; index < value_count; index++) {
            const auto number = static_cast<int32_t>(index) - 10;
            arguments.push_back(index % 2 == 0 ? to_argument(number + 0.5) : to_argument(number));
            expected.push_back(index % 2 == 0 ? number + 0.5 : number);
            kinds += index % 2 == 0 ? 'd' : 'i';
        }

        arguments[1] = reinterpret_cast<uint64_t>(kinds.c_str());

        const auto results = code.run(arguments, 2);
        EXPECT_EQ(output, expected) << size;
        EXPECT_EQ(from_result<double>(results[0]), -9.5) << size;
        EXPECT_EQ(from_result<int32_t>(results[1]), 9) << size;
    }
}

TEST(large_frame_operations, many_values_without_a_slot) {
    //the places of the registers are too far away on their own
    constexpr size_t value_count = 6000;
    generated_code code([](const generated_code &generated) {
        std::vector<shade::machine_register> values;

        for (size_t index = 0; index < value_count; index++) {
            values.push_back(generated.argument(index, types[index % 6]));
        }

        for (size_t index = 0; index < value_count; index++) {
            generated.store_result(index, values[index]);
        }
    });
    std::vector<uint64_t> arguments;
    std::vector<uint64_t> expected;

    for (size_t index = 0; index < value_count; index++) {
        arguments.push_back(get_bits(index, machine_type::i64));
        expected.push_back(get_bits(index, types[index % 6]));
    }

    EXPECT_EQ(code.run(arguments, value_count), expected);
}
