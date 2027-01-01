//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <iterator>
#include <stdexcept>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/targets/native/lowering/parameter_passing.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/function_signature.hpp>

#include "../executed_program.hpp"

using shade::block_number;
using shade::bytecode_type;
using shade::function_builder;
using shade::function_signature;

namespace {
    constexpr uint64_t object = 0x1234'5678'9ABC'DEF0;
    /// More than can be passed directly, so that several are in memory.
    constexpr size_t largest_parameter_count = 40;
    constexpr bytecode_type mixed_types[] = {bytecode_type::i8, bytecode_type::f32, bytecode_type::i64, bytecode_type::f64, bytecode_type::i16, bytecode_type::i32, bytecode_type::boolean, bytecode_type::address};

    enum class result_place {
        none,
        registers,
        memory
    };

    enum class call_kind {
        call,
        call_address,
        from_cpp
    };

    struct passing_case {
        std::vector<bytecode_type> parameter_types;
        result_place results = result_place::none;
        call_kind kind = call_kind::call_address;
        /// Whether the function that is called has an object parameter. `call_address` always passes one here.
        bool has_object = false;
    };

    /// The bits of the argument at this index. No two arguments of a type of at least 8 bits are the same.
    uint64_t get_bits(const size_t index, const bytecode_type type) {
        switch (type) {
            case bytecode_type::f32:
                return std::bit_cast<uint32_t>(static_cast<float>(index) + 0.5F);
            case bytecode_type::f64:
                return std::bit_cast<uint64_t>(static_cast<double>(index) + 0.25);
            case bytecode_type::boolean:
                return index % 3 == 0 ? 1 : 0;
            default:
                return index + 100;
        }
    }

    /// Function 1 stores all that it receives in the module variable, after a call that can change every register. Function 0 calls it twice, because a wrong place for the object could also damage the stack. It returns the results of the second call.
    void expect_values_arrive(const passing_case &properties) {
        executed_program program;
        program.program.module_variables = {{.path = "received", .size = (largest_parameter_count + 2) * 8, .alignment = 8}};
        function_signature signature{.parameters = properties.parameter_types, .has_object = properties.has_object};

        if (properties.results == result_place::registers) {
            signature.results = {bytecode_type::i64, bytecode_type::f64};
        } else if (properties.results == result_place::memory) {
            signature.parameters.insert(signature.parameters.begin(), bytecode_type::address);
        }

        const auto caller = program.add_function({.results = {bytecode_type::i64, bytecode_type::f64}});
        const auto callee = program.add_function(signature);
        const auto get_received = program.add_function({.results = {bytecode_type::address}});
        auto signature_of_value = signature;
        signature_of_value.has_object = true;
        program.program.signatures = {signature_of_value};
        const size_t first_parameter = properties.results == result_place::memory ? 1 : 0;

        function_builder caller_builder(program.program, caller);
        const auto result_slot = caller_builder.add_slot(24, 8);
        auto first_result = caller_builder.constants.integer(bytecode_type::i64, 1);
        auto second_result = caller_builder.constants.floating_point(bytecode_type::f64, 1);

        for (size_t call = 0; call < 2; call++) {
            std::vector<shade::register_number> arguments;

            if (properties.results == result_place::memory) {
                arguments.push_back(caller_builder.constants.slot_address(result_slot));
            }

            for (size_t index = 0; index < properties.parameter_types.size(); index++) {
                const auto type = properties.parameter_types[index];
                const auto bits = get_bits(index, type);

                if (type == bytecode_type::f32) {
                    arguments.push_back(caller_builder.constants.floating_point(type, std::bit_cast<float>(static_cast<uint32_t>(bits))));
                } else if (type == bytecode_type::f64) {
                    arguments.push_back(caller_builder.constants.floating_point(type, std::bit_cast<double>(bits)));
                } else if (type == bytecode_type::boolean) {
                    arguments.push_back(caller_builder.constants.boolean(bits == 1));
                } else if (type == bytecode_type::address) {
                    arguments.push_back(caller_builder.constants.address(bits));
                } else {
                    arguments.push_back(caller_builder.constants.integer(type, bits));
                }
            }

            if (properties.kind == call_kind::call_address || properties.has_object) {
                arguments.push_back(caller_builder.constants.address(object));
            }

            const auto results = properties.kind == call_kind::call_address ? caller_builder.calls.call_address(caller_builder.constants.function_address(callee), shade::signature_number{0}, arguments) : caller_builder.calls.call(callee, arguments);

            if (properties.results == result_place::registers) {
                first_result = results[0];
                second_result = results[1];
            }
        }

        if (properties.results == result_place::memory) {
            const auto address = caller_builder.constants.slot_address(result_slot);
            first_result = caller_builder.memory.load(bytecode_type::i64, address, 0);
            second_result = caller_builder.memory.load(bytecode_type::f64, address, 16);
        }

        caller_builder.block_ends.return_values({first_result, second_result});

        function_builder builder(program.program, callee);
        const auto received = builder.calls.call(get_received, {}).front();

        for (size_t index = first_parameter; index < signature.get_argument_types().size(); index++) {
            builder.memory.store(received, builder.get_parameter(block_number{0}, index), (index - first_parameter) * 8);
        }

        const auto integer = builder.constants.integer(bytecode_type::i64, 77);
        const auto number = builder.constants.floating_point(bytecode_type::f64, 7.5);

        if (properties.results == result_place::memory) {
            builder.memory.store(builder.get_parameter(block_number{0}, 0), integer, 0);
            builder.memory.store(builder.get_parameter(block_number{0}, 0), number, 16);
        }

        builder.block_ends.return_values(properties.results == result_place::registers ? std::vector{integer, number} : std::vector<shade::register_number>{});
        function_builder received_builder(program.program, get_received);
        received_builder.block_ends.return_values({received_builder.constants.variable_address(shade::variable_number{0})});
        program.generate();

        uint64_t result_memory[3] = {};
        std::vector<uint64_t> results;

        if (properties.kind == call_kind::from_cpp) {
            std::vector<uint64_t> arguments;

            if (properties.results == result_place::memory) {
                arguments.push_back(reinterpret_cast<uint64_t>(result_memory));
            }

            for (size_t index = 0; index < properties.parameter_types.size(); index++) {
                arguments.push_back(get_bits(index, properties.parameter_types[index]));
            }

            if (properties.has_object) {
                arguments.push_back(object);
            }

            results = program.run(arguments, callee);

            if (properties.results == result_place::memory) {
                results = {result_memory[0], result_memory[2]};
            }
        } else {
            results = program.run({}, caller);
        }

        const auto message = std::format("{} parameters of {}, result {}, call {}, object {}", properties.parameter_types.size(), properties.parameter_types.empty() ? "" : shade::get_name(properties.parameter_types.front()), static_cast<int>(properties.results), static_cast<int>(properties.kind), properties.has_object);

        if (properties.results != result_place::none) {
            EXPECT_EQ(results, (std::vector{uint64_t{77}, std::bit_cast<uint64_t>(7.5)})) << message;
        }

        const auto *const values = reinterpret_cast<const uint64_t *>(program.run({}, get_received)[0]);

        for (size_t index = 0; index < properties.parameter_types.size(); index++) {
            EXPECT_EQ(values[index], get_bits(index, properties.parameter_types[index])) << message << ", parameter " << index;
        }

        EXPECT_EQ(values[properties.parameter_types.size()], properties.has_object ? object : 0) << message;
    }

    /// Calls the function with every number of parameters, every kind of them and every kind of result.
    void expect_all_values_arrive(const call_kind kind, const bool has_object) {
        for (size_t count = 0; count <= largest_parameter_count; count++) {
            std::vector<bytecode_type> mixed;

            for (size_t index = 0; index < count; index++) {
                mixed.push_back(mixed_types[index % std::size(mixed_types)]);
            }

            for (const auto &types : {mixed, std::vector(count, bytecode_type::i64), std::vector(count, bytecode_type::i8), std::vector(count, bytecode_type::f64), std::vector(count, bytecode_type::f32)}) {
                for (const auto results : {result_place::none, result_place::registers, result_place::memory}) {
                    expect_values_arrive({.parameter_types = types, .results = results, .kind = kind, .has_object = has_object});
                }
            }
        }
    }
}

TEST(parameter_passing, function_without_an_object_parameter_ignores_the_object) {
    expect_all_values_arrive(call_kind::call_address, false);
}

TEST(parameter_passing, object_through_an_address) {
    expect_all_values_arrive(call_kind::call_address, true);
}

TEST(parameter_passing, object_of_a_direct_call) {
    expect_all_values_arrive(call_kind::call, true);
}

TEST(parameter_passing, object_from_cpp) {
    expect_all_values_arrive(call_kind::from_cpp, true);
}

TEST(parameter_passing, functions_with_and_without_an_object_have_their_own_entry) {
    //both have the same other parameters
    executed_program program;
    const auto with_object = program.add_function({.parameters = {bytecode_type::i64}, .results = {bytecode_type::address}, .has_object = true});
    const auto without_object = program.add_function({.parameters = {bytecode_type::i64}, .results = {bytecode_type::address}});
    function_builder builder(program.program, with_object);
    builder.block_ends.return_values({builder.get_parameter(block_number{0}, 1)});
    function_builder other_builder(program.program, without_object);
    other_builder.block_ends.return_values({other_builder.conversions.integer_to_address(other_builder.get_parameter(block_number{0}, 0))});
    program.generate();

    EXPECT_EQ(program.run({5, 6}, with_object), std::vector<uint64_t>{6});
    EXPECT_EQ(program.run({5}, without_object), std::vector<uint64_t>{5});
    //who calls a function value does not know whether it has an object
    EXPECT_EQ(program.run({5, 6}, without_object), std::vector<uint64_t>{5});
    EXPECT_THROW((void) program.run_to_end({5}, with_object), std::invalid_argument);
    EXPECT_THROW((void) program.run_to_end({5, 6, 7}, with_object), std::invalid_argument);
    EXPECT_THROW((void) program.run_to_end({5, 6, 7}, without_object), std::invalid_argument);
    EXPECT_THROW((void) program.run_to_end({}, without_object), std::invalid_argument);
}

TEST(parameter_passing, size_of_the_arguments_in_memory) {
    for (const bool has_object : {false, true}) {
        const auto get_size = [&](const size_t parameter_count) {
            return shade::parameter_passing::get_slot_size({.parameters = std::vector(parameter_count, bytecode_type::i64), .has_object = has_object});
        };

        EXPECT_EQ(get_size(0), 0);
        EXPECT_EQ(get_size(31), 0);
        //the 31st parameter is then the address of the memory
        EXPECT_EQ(get_size(32), 2 * 8);
        EXPECT_EQ(get_size(40), 10 * 8);
    }
}

TEST(parameter_passing, size_of_simd_arguments_in_memory) {
    const auto get_size = [](const std::vector<bytecode_type> &parameters) { return shade::parameter_passing::get_slot_size({.parameters = parameters}); };

    //a value of 128 bits counts as one of the 31, and one of 256 bits as two
    EXPECT_EQ(get_size(std::vector(31, bytecode_type::f32x4)), 0);
    EXPECT_EQ(get_size(std::vector(32, bytecode_type::f32x4)), 2 * 16);
    EXPECT_EQ(get_size(std::vector(15, bytecode_type::f32x8)), 0);
    EXPECT_EQ(get_size(std::vector(16, bytecode_type::f32x8)), 32);

    auto mixed = std::vector(15, bytecode_type::f32x8);
    mixed.push_back(bytecode_type::i8);
    EXPECT_EQ(get_size(mixed), 0);
    mixed.push_back(bytecode_type::i8);
    EXPECT_EQ(get_size(mixed), 2 * 8);
    //a value of 256 bits does not fit in the last place, which is then the address
    mixed = std::vector(29, bytecode_type::i64);
    mixed.push_back(bytecode_type::f32x8);
    EXPECT_EQ(get_size(mixed), 0);
    mixed.push_back(bytecode_type::i64);
    EXPECT_EQ(get_size(mixed), 32 + 8);
}

TEST(parameter_passing, simd_values) {
    const std::vector<std::vector<bytecode_type>> type_lists = {
        {bytecode_type::i32x4},
        {bytecode_type::i32x8},
        {bytecode_type::i32x4, bytecode_type::i32x8},
        {bytecode_type::i32x8, bytecode_type::i64, bytecode_type::f64},
        {bytecode_type::i64, bytecode_type::i32x4, bytecode_type::f32, bytecode_type::i32x8, bytecode_type::i8}
    };

    for (const auto &types : type_lists) {
        for (size_t count = 1; count <= largest_parameter_count; count++) {
            for (const bool has_object : {false, true}) {
                SCOPED_TRACE(std::format("{} parameters, {} types, the first one is {}, object {}", count, types.size(), shade::get_name(types.front()), has_object));
                //the caller loads every argument from memory, and the function stores all of them in other memory
                constexpr size_t value_size = 32;
                function_signature signature{.parameters = {bytecode_type::address}, .results = {bytecode_type::i32x8}, .has_object = has_object};

                for (size_t index = 0; index < count; index++) {
                    signature.parameters.push_back(types[index % types.size()]);
                }

                executed_program program;
                const auto caller = program.add_function({.parameters = {bytecode_type::address, bytecode_type::address}});
                const auto callee = program.add_function(signature);
                auto signature_of_value = signature;
                signature_of_value.has_object = true;
                program.program.signatures = {signature_of_value};
                function_builder builder(program.program, caller);
                const auto source = builder.get_parameter(block_number{0}, 0);
                const auto target = builder.get_parameter(block_number{0}, 1);
                std::vector arguments = {target};

                for (size_t index = 0; index < count; index++) {
                    arguments.push_back(builder.memory.load(signature.parameters[index + 1], source, index * value_size));
                }

                arguments.push_back(builder.constants.address(object));
                //through its address, so a function without the object ignores it
                const auto result = builder.calls.call_address(builder.constants.function_address(callee), shade::signature_number{0}, arguments).front();
                builder.memory.store(target, result, (count + 1) * value_size);
                builder.block_ends.return_values();

                function_builder callee_builder(program.program, callee);
                const auto received = callee_builder.get_parameter(block_number{0}, 0);

                for (size_t index = 0; index < count; index++) {
                    callee_builder.memory.store(received, callee_builder.get_parameter(block_number{0}, index + 1), index * value_size);
                }

                if (has_object) {
                    callee_builder.memory.store(received, callee_builder.get_parameter(block_number{0}, count + 1), count * value_size);
                }

                callee_builder.block_ends.return_values({callee_builder.simd.splat(bytecode_type::i32x8, callee_builder.constants.integer(bytecode_type::i32, 9))});
                program.generate();

                std::vector<uint8_t> values(count * value_size);
                std::vector<uint8_t> expected((count + 2) * value_size);

                for (size_t index = 0; index < values.size(); index++) {
                    values[index] = static_cast<uint8_t>(index * 11 + index / 256 + 1);
                }

                for (size_t index = 0; index < count; index++) {
                    std::copy_n(values.begin() + static_cast<std::ptrdiff_t>(index * value_size), get_size(signature.parameters[index + 1]), expected.begin() + static_cast<std::ptrdiff_t>(index * value_size));
                }

                if (has_object) {
                    std::memcpy(expected.data() + count * value_size, &object, sizeof(object));
                }

                for (size_t index = 0; index < 8; index++) {
                    expected[(count + 1) * value_size + index * 4] = 9;
                }

                std::vector<uint8_t> result_bytes(expected.size());
                (void) program.run({reinterpret_cast<uint64_t>(values.data()), reinterpret_cast<uint64_t>(result_bytes.data())}, caller);
                EXPECT_EQ(result_bytes, expected);
            }
        }
    }
}
