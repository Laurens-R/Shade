//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <array>
#include <cstdint>
#include <cstring>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/targets/native/machine/c_call_signature.hpp>
#include <compiler/backend/targets/native/machine/shared_slot.hpp>
#include <tests/c_library/test_library.h>

#include "generated_code.hpp"

using shade::c_call_parameter;
using shade::c_call_signature;
using shade::c_call_struct;
using shade::machine_type;
using shade::shared_slot;

namespace {
    /// A call for which the addresses of all structs are known. Every argument is an `i64`, with a smaller type in its lowest bits.
    struct c_call {
        uint64_t function = 0;
        c_call_signature signature;
        std::vector<uint64_t> arguments;
        uint64_t result = 0;
    };

    /// Does all calls in one function, so that they share their slots.
    void run_calls(const std::vector<c_call> &calls) {
        generated_code code([&](const generated_code &generated) {
            const auto create_constant = [&](const machine_type type, const uint64_t bits) {
                const auto value = generated.create(type);
                generated.code.values.constant(value, bits);

                return value;
            };

            for (const auto &call : calls) {
                std::vector<shade::machine_register> arguments;

                for (size_t index = 0; index < call.arguments.size(); index++) {
                    arguments.push_back(create_constant(call.signature.parameters[index].type, call.arguments[index]));
                }

                generated.code.c_calls.call_c(create_constant(machine_type::i64, call.function), call.signature, arguments, call.signature.result_structure ? std::optional(create_constant(machine_type::i64, call.result)) : std::nullopt);
            }
        });

        (void) code.run({});
    }

    template <typename type>
    uint64_t get_address(type *value) {
        return reinterpret_cast<uint64_t>(value);
    }

    /// A struct with different bytes for each seed.
    template <typename type>
    type create_struct(const uint8_t seed) {
        type value;
        auto *const bytes = reinterpret_cast<uint8_t *>(&value);

        for (size_t index = 0; index < sizeof(type); index++) {
            bytes[index] = static_cast<uint8_t>(index * 5 + seed);
        }

        return value;
    }

    template <typename type>
    bool is_equal(const type &first, const type &second) {
        return std::memcmp(&first, &second, sizeof(type)) == 0;
    }

    template <typename type>
    constexpr c_call_parameter struct_parameter = {.type = machine_type::i64, .structure = c_call_struct{.size = sizeof(type), .alignment = alignof(type)}};

    constexpr c_call_parameter address = {.type = machine_type::i64};
    constexpr c_call_parameter number = {.type = machine_type::i32};
}

TEST(shared_slots, slot_is_as_large_as_the_largest_use) {
    generated_code code([](const generated_code &generated) {
        const auto &functions = generated.code.functions;
        const auto small = functions.get_shared_slot(shared_slot::memory_arguments, 8, 8);
        const auto other = functions.get_shared_slot(shared_slot::c_arguments, 16, 8);
        const auto large = functions.get_shared_slot(shared_slot::memory_arguments, 4000, 16);
        const auto last = functions.get_shared_slot(shared_slot::memory_arguments, 8, 8);
        EXPECT_EQ(small.number, large.number);
        EXPECT_EQ(small.number, last.number);
        EXPECT_NE(small.number, other.number);

        const auto small_address = generated.create(machine_type::i64);
        const auto other_address = generated.create(machine_type::i64);
        const auto end_address = generated.create(machine_type::i64);
        const auto value = generated.create(machine_type::i64);
        generated.code.values.slot_address(small_address, small);
        generated.code.values.slot_address(other_address, other);
        generated.code.values.slot_address(end_address, small, 3992);
        generated.store_result(0, small_address);
        generated.store_result(1, end_address);

        //both ends are used, and the other slot is not a part of it
        for (const auto &[place, bits] : {std::pair{other_address, 1}, std::pair{small_address, 2}, std::pair{end_address, 3}}) {
            generated.code.values.constant(value, bits);
            generated.code.values.store(place, 0, value);
        }

        for (const auto &[index, place] : {std::pair{2, other_address}, std::pair{3, small_address}, std::pair{4, end_address}}) {
            generated.code.values.load(value, place, 0);
            generated.store_result(index, value);
        }
    });

    const auto results = code.run({}, 5);
    EXPECT_EQ(results[0] % 16, 0);
    EXPECT_EQ(results[1] - results[0], 3992);
    EXPECT_EQ(std::vector(results.begin() + 2, results.end()), (std::vector<uint64_t>{1, 2, 3}));
}

TEST(shared_slots, calls_with_different_arguments_on_the_stack) {
    //the second call needs less of the slot than the first one, and the last one more
    std::array<double, 20> first{};
    std::array<double, 20> second{};
    std::array<double, 20> third{};
    const auto create_call = [](std::array<double, 20> &output, const char *const types, const size_t count, const uint32_t start) {
        c_call call{.function = get_address(&store_variable), .signature = {.parameters = {address, address}, .first_variable_argument = 2}, .arguments = {get_address(output.data()), get_address(types)}};

        for (uint32_t index = 0; index < count; index++) {
            call.signature.parameters.push_back(number);
            call.arguments.push_back(start + index);
        }

        return call;
    };

    run_calls({create_call(first, "iiiiiiiiiiii", 12, 100), create_call(second, "iii", 3, 200), create_call(third, "iiiiiiiiiiiiiiiiiiii", 20, 300)});

    for (size_t index = 0; index < 20; index++) {
        EXPECT_EQ(first[index], index < 12 ? 100.0 + static_cast<double>(index) : 0) << index;
        EXPECT_EQ(second[index], index < 3 ? 200.0 + static_cast<double>(index) : 0) << index;
        EXPECT_EQ(third[index], 300.0 + static_cast<double>(index)) << index;
    }
}

namespace {
    /// Several structs in one call must not share a copy, and the result must not change the arguments of the next call.
    template <typename first_type, typename second_type>
    void test_two_types(void (*store_first)(first_type *, double *, int32_t, ...), first_type (*return_first)(first_type, int32_t), void (*store_second)(second_type *, double *, int32_t, ...), second_type (*return_second)(second_type, int32_t)) {
        const std::array first_values = {create_struct<first_type>(1), create_struct<first_type>(50), create_struct<first_type>(99)};
        const std::array second_values = {create_struct<second_type>(3), create_struct<second_type>(70), create_struct<second_type>(120)};
        std::array<first_type, 3> first_output{};
        std::array<second_type, 3> second_output{};
        std::array<double, 4> numbers{};
        first_type first_result{};
        second_type second_result{};

        const auto create_store = [&]<typename type>(void (*store)(type *, double *, int32_t, ...), const std::array<type, 3> &values, std::array<type, 3> &output) {
            const auto structure = struct_parameter<type>;

            return c_call{.function = get_address(store), .signature = {.parameters = {address, address, number, structure, number, structure, number, structure, number}, .first_variable_argument = 3}, .arguments = {get_address(output.data()), get_address(numbers.data()), 3, get_address(&values[0]), 1, get_address(&values[1]), 2, get_address(&values[2]), 3}};
        };

        const auto create_return = []<typename type>(type (*return_value)(type, int32_t), const type &value, type &output) {
            return c_call{.function = get_address(return_value), .signature = {.parameters = {struct_parameter<type>, number}, .result_structure = struct_parameter<type>.structure}, .arguments = {get_address(&value), 5}, .result = get_address(&output)};
        };

        run_calls({create_store(store_first, first_values, first_output), create_return(return_second, second_values[1], second_result), create_store(store_second, second_values, second_output), create_return(return_first, first_values[2], first_result)});

        for (size_t index = 0; index < 3; index++) {
            EXPECT_TRUE(is_equal(first_output[index], first_values[index])) << index;
            EXPECT_TRUE(is_equal(second_output[index], second_values[index])) << index;
        }

        EXPECT_TRUE(is_equal(first_result, first_values[2]));
        EXPECT_TRUE(is_equal(second_result, second_values[1]));
    }

    /// Two structs in registers, of which each one needs a copy to be read, and the rest on the stack.
    template <typename type>
    void test_registers(void (*store)(type *, double *, int64_t, int32_t, int8_t, int64_t, int64_t, float, double, float, float, float, float, type, int8_t, float, type, int16_t)) {
        const std::array values = {create_struct<type>(11), create_struct<type>(140)};
        std::array<type, 2> output{};
        std::array<double, 14> numbers{};
        const c_call_parameter small{.type = machine_type::i8};
        const c_call_parameter single{.type = machine_type::f32};
        const c_call_parameter floating_point{.type = machine_type::f64};
        const c_call call{.function = get_address(store), .signature = {.parameters = {address, address, address, number, small, address, address, single, floating_point, single, single, single, single, struct_parameter<type>, small, single, struct_parameter<type>, {.type = machine_type::i16}}}, .arguments = {get_address(output.data()), get_address(numbers.data()), 1, 2, 3, 4, 5, 0, 0, 0, 0, 0, 0, get_address(&values[0]), 12, 0, get_address(&values[1]), 14}};
        run_calls({call, call});

        EXPECT_TRUE(is_equal(output[0], values[0]));
        EXPECT_TRUE(is_equal(output[1], values[1]));
        EXPECT_EQ(numbers, (std::array<double, 14>{1, 2, 3, 4, 5, 0, 0, 0, 0, 0, 0, 12, 0, 14}));
    }
}

TEST(shared_slots, copies_of_structs) {
    test_two_types(&store_variable_bytes_7, &return_bytes_7, &store_variable_bytes_24, &return_bytes_24);
    test_two_types(&store_variable_bytes_17, &return_bytes_17, &store_variable_bytes_3, &return_bytes_3);
    test_two_types(&store_variable_bytes_5, &return_bytes_5, &store_variable_bytes_1, &return_bytes_1);
    test_registers(&store_after_registers_bytes_3);
    test_registers(&store_after_registers_bytes_7);
    test_registers(&store_after_registers_bytes_17);
}
