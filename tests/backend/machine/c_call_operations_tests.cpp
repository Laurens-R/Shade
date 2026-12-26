//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/backend_exception.hpp>
#include <compiler/backend/targets/native/machine/c_call_signature.hpp>
#include <shared/limits.hpp>
#include <tests/c_library/test_library.h>

#include "generated_code.hpp"

using shade::machine_type;

namespace {
    /// Calls a C function with these values. Each type of C++ gives the type of the parameter.
    template <typename... types>
    uint64_t call(const uint64_t address, const std::optional<machine_type> result, const std::optional<size_t> first_variable_argument, const types... values) {
        shade::c_call_signature signature{.parameters = {{.type = get_machine_type<types>(), .is_signed = std::is_signed_v<types>}...}, .result = result, .first_variable_argument = first_variable_argument};

        generated_code code([&](const generated_code &generated) {
            const auto function = generated.create(machine_type::i64);
            generated.code.values.constant(function, address);
            std::vector<shade::machine_register> arguments;

            for (size_t index = 0; index < signature.parameters.size(); index++) {
                arguments.push_back(generated.argument(index, signature.parameters[index].type));
            }

            const auto value = generated.create(result.value_or(machine_type::i64));
            generated.code.c_calls.call_c(function, signature, arguments, result ? std::optional(value) : std::nullopt);

            if (result) {
                generated.store_result(0, value);
            }
        });

        return code.run({to_argument(values)...})[0];
    }

    template <typename function_type>
    uint64_t get_address(function_type *function) {
        return reinterpret_cast<uint64_t>(function);
    }

    template <typename type>
    type call_with_result(type (*function)(type), const type value) {
        return from_result<type>(call(get_address(function), get_machine_type<type>(), std::nullopt, value));
    }

    template <typename type>
    int64_t to_address(type *values) {
        return reinterpret_cast<int64_t>(values);
    }
}

TEST(c_call_operations, small_integers_in_registers_and_next_to_each_other_on_the_stack) {
    std::vector<int64_t> output(16);
    call(get_address(&store_integers), std::nullopt, std::nullopt, to_address(output.data()), int8_t{-1}, uint8_t{255}, int16_t{-300}, uint16_t{65'535}, int32_t{-70'000}, uint32_t{4'000'000'000}, int64_t{-5'000'000'000}, int8_t{-128}, uint8_t{200}, int16_t{-32'768}, int8_t{127}, std::numeric_limits<int32_t>::min(), uint8_t{1}, std::numeric_limits<int64_t>::max(), uint16_t{40'000}, int8_t{-2});

    EXPECT_EQ(output, (std::vector<int64_t>{-1, 255, -300, 65'535, -70'000, 4'000'000'000, -5'000'000'000, -128, 200, -32'768, 127, std::numeric_limits<int32_t>::min(), 1, std::numeric_limits<int64_t>::max(), 40'000, -2}));
}

TEST(c_call_operations, integers_and_floating_point_are_mixed) {
    std::vector<double> output(18);
    call(get_address(&store_mixed), std::nullopt, std::nullopt, to_address(output.data()), int32_t{-1}, 2.5f, int64_t{3}, 4.25, int8_t{-5}, 6.5f, 7.5f, 8.125, uint8_t{250}, 10.5, 11.5f, 12.25, 13.5f, 14.75, 15.5f, int16_t{-16}, int8_t{-17}, int8_t{18});

    EXPECT_EQ(output, (std::vector<double>{-1, 2.5, 3, 4.25, -5, 6.5, 7.5, 8.125, 250, 10.5, 11.5, 12.25, 13.5, 14.75, 15.5, -16, -17, 18}));
}

TEST(c_call_operations, maximum_number_of_arguments) {
    std::vector<double> output(31);
    call(get_address(&store_32_values), std::nullopt, std::nullopt, to_address(output.data()), int8_t{-1}, 2.0f, int64_t{3}, 4.0, int16_t{-5}, int32_t{6}, int8_t{-7}, 8.0f, int64_t{9}, 10.0, int16_t{-11}, int32_t{12}, int8_t{-13}, 14.0f, int64_t{15}, 16.0, int16_t{-17}, int32_t{18}, int8_t{-19}, 20.0f, int64_t{21}, 22.0, int16_t{-23}, int32_t{24}, int8_t{-25}, 26.0f, int64_t{27}, 28.0, int16_t{-29}, int32_t{30}, int8_t{-31});

    EXPECT_EQ(output, (std::vector<double>{-1, 2, 3, 4, -5, 6, -7, 8, 9, 10, -11, 12, -13, 14, 15, 16, -17, 18, -19, 20, 21, 22, -23, 24, -25, 26, 27, 28, -29, 30, -31}));
}

TEST(c_call_operations, too_many_arguments) {
    const shade::c_call_signature signature{.parameters = std::vector<shade::c_call_parameter>(shade::limits::maximum_c_value_count + 1), .result = {}, .first_variable_argument = {}};

    EXPECT_THROW(generated_code([&](const generated_code &generated) {
        const auto value = generated.create(machine_type::i32);
        generated.code.values.constant(value, 0);
        generated.code.c_calls.call_c(generated.arguments, signature, std::vector(signature.parameters.size(), value), std::nullopt);
    }), shade::backend_exception);
}

TEST(c_call_operations, variable_arguments) {
    std::vector<double> output(4);
    call(get_address(&store_variable), std::nullopt, 2, to_address(output.data()), to_address("idld"), int32_t{-1}, 2.5, int64_t{-5'000'000'000}, 4.5);

    EXPECT_EQ(output, (std::vector<double>{-1, 2.5, -5'000'000'000, 4.5}));
}

TEST(c_call_operations, more_variable_arguments_than_registers) {
    std::vector<double> output(20);
    call(get_address(&store_variable), std::nullopt, 2, to_address(output.data()), to_address("didididididididididi"), 1.5, int32_t{-2}, 3.5, int32_t{-4}, 5.5, int32_t{-6}, 7.5, int32_t{-8}, 9.5, int32_t{-10}, 11.5, int32_t{-12}, 13.5, int32_t{-14}, 15.5, int32_t{-16}, 17.5, int32_t{-18}, 19.5, int32_t{-20});

    EXPECT_EQ(output, (std::vector<double>{1.5, -2, 3.5, -4, 5.5, -6, 7.5, -8, 9.5, -10, 11.5, -12, 13.5, -14, 15.5, -16, 17.5, -18, 19.5, -20}));
}

TEST(c_call_operations, function_with_variable_arguments_is_called_without_them) {
    EXPECT_EQ(call(get_address(&add_integers), machine_type::i64, 1, int32_t{0}), 0);
}

TEST(c_call_operations, results) {
    EXPECT_EQ(call_with_result(&return_i8, int8_t{-128}), -128);
    EXPECT_EQ(call_with_result(&return_u16, uint16_t{65'535}), 65'535);
    EXPECT_EQ(call_with_result(&return_i64, std::numeric_limits<int64_t>::min()), std::numeric_limits<int64_t>::min());
    EXPECT_EQ(call_with_result(&return_f32, -1.5f), -1.5f);
    EXPECT_EQ(call_with_result(&return_f64, 1e300), 1e300);
    EXPECT_TRUE(from_result<uint8_t>(call(get_address(&return_bool), machine_type::i8, std::nullopt, uint8_t{1})) == 1);
    EXPECT_TRUE(from_result<uint8_t>(call(get_address(&return_bool), machine_type::i8, std::nullopt, uint8_t{0})) == 0);
}
