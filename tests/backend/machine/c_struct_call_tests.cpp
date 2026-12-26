//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/backend_exception.hpp>
#include <compiler/backend/targets/native/machine/c_call_signature.hpp>
#include <tests/c_library/test_library.h>

#include "generated_code.hpp"

using shade::c_call_parameter;
using shade::c_call_signature;
using shade::c_call_struct;
using shade::machine_type;

namespace {
    template <typename type>
    c_call_parameter create_parameter() {
        if constexpr (std::is_pointer_v<type>) {
            return {.type = machine_type::i64};
        } else {
            return {.type = get_machine_type<type>(), .is_signed = std::is_signed_v<type>};
        }
    }

    /// Calls a C function with these arguments. A struct is the address of its memory.
    void call(const uint64_t address, const c_call_signature &signature, const std::vector<uint64_t> &arguments, const std::optional<uint64_t> result = std::nullopt) {
        generated_code code([&](const generated_code &generated) {
            const auto function = generated.create(machine_type::i64);
            generated.code.values.constant(function, address);
            std::vector<shade::machine_register> registers;

            for (size_t index = 0; index < signature.parameters.size(); index++) {
                registers.push_back(generated.argument(index, signature.parameters[index].type));
            }

            std::optional<shade::machine_register> result_address;

            if (result) {
                result_address = generated.create(machine_type::i64);
                generated.code.values.constant(*result_address, *result);
            }

            generated.code.c_calls.call_c(function, signature, registers, result_address);
        });

        (void) code.run(arguments);
    }

    template <typename type>
    uint64_t to_bits(const type value) {
        if constexpr (std::is_pointer_v<type>) {
            return reinterpret_cast<uint64_t>(value);
        } else {
            return to_argument(value);
        }
    }

    /// Whether the fields are equal. The bytes between them have no fixed value.
    template <typename type>
    bool is_equal(const type &first, const type &second) {
        const auto compare = [](const auto &...fields) {
            return [&fields...](const auto &...others) {
                return ((std::memcmp(&fields, &others, sizeof(fields)) == 0) && ...);
            };
        };

        if constexpr (requires { first.v; }) {
            return compare(first.v)(second.v);
        } else if constexpr (requires { first.c; }) {
            return compare(first.a, first.b, first.c)(second.a, second.b, second.c);
        } else {
            return compare(first.a, first.b)(second.a, second.b);
        }
    }

    /// The values for one call, and what C has stored.
    template <typename type>
    struct struct_test {
        static constexpr uint8_t untouched = 0xA5;

        c_call_struct structure;
        std::array<type, 2> values{};
        /// One more than is written.
        std::array<type, 3> structs{};
        std::array<double, 15> numbers{};

        explicit struct_test(const std::optional<machine_type> floating_point_type) : structure{.size = sizeof(type), .alignment = alignof(type), .floating_point_type = floating_point_type} {
            auto *const bytes = reinterpret_cast<uint8_t *>(values.data());

            for (size_t index = 0; index < sizeof(values); index++) {
                bytes[index] = static_cast<uint8_t>(index * 7 + 1);
            }

            std::memset(structs.data(), untouched, sizeof(structs));
        }

        [[nodiscard]] c_call_parameter parameter() const {
            return {.type = machine_type::i64, .is_signed = true, .structure = structure};
        }

        void expect_structs(const size_t count) const {
            for (size_t index = 0; index < count; index++) {
                EXPECT_TRUE(is_equal(structs[index], values[index])) << "struct " << index;
            }

            std::array<uint8_t, sizeof(type)> expected{};
            expected.fill(untouched);
            EXPECT_EQ(std::memcmp(&structs[count], expected.data(), sizeof(type)), 0) << "the memory after the last struct has changed";
        }
    };

    template <typename type>
    void test_struct(const std::optional<machine_type> floating_point_type, void (*store)(type *, double *, type, int8_t), type (*return_value)(type, int32_t), void (*store_after_registers)(type *, double *, int64_t, int32_t, int8_t, int64_t, int64_t, float, double, float, float, float, float, type, int8_t, float, type, int16_t), void (*store_variable)(type *, double *, int32_t, ...)) {
        const auto address = create_parameter<int64_t *>();
        const auto small = create_parameter<int8_t>();
        const auto number = create_parameter<int32_t>();
        const auto large = create_parameter<int64_t>();
        const auto single = create_parameter<float>();

        {
            SCOPED_TRACE("first registers");
            struct_test<type> test(floating_point_type);
            call(reinterpret_cast<uint64_t>(store), {.parameters = {address, address, test.parameter(), small}}, {to_bits(test.structs.data()), to_bits(test.numbers.data()), to_bits(&test.values[0]), to_bits(int8_t{-3})});
            test.expect_structs(1);
            EXPECT_EQ(test.numbers[0], -3);
        }

        {
            SCOPED_TRACE("result");
            struct_test<type> test(floating_point_type);
            call(reinterpret_cast<uint64_t>(return_value), {.parameters = {test.parameter(), number}, .result_structure = test.structure}, {to_bits(&test.values[0]), to_bits(int32_t{5})}, to_bits(&test.structs[0]));
            test.expect_structs(1);
        }

        {
            SCOPED_TRACE("after the registers");
            struct_test<type> test(floating_point_type);
            call(reinterpret_cast<uint64_t>(store_after_registers), {.parameters = {address, address, large, number, small, large, large, single, create_parameter<double>(), single, single, single, single, test.parameter(), small, single, test.parameter(), create_parameter<int16_t>()}}, {to_bits(test.structs.data()), to_bits(test.numbers.data()), to_bits(int64_t{-1}), to_bits(int32_t{-2}), to_bits(int8_t{-3}), to_bits(int64_t{4}), to_bits(int64_t{5}), to_bits(6.5F), to_bits(7.5), to_bits(8.5F), to_bits(9.5F), to_bits(10.5F), to_bits(11.5F), to_bits(&test.values[0]), to_bits(int8_t{-12}), to_bits(13.5F), to_bits(&test.values[1]), to_bits(int16_t{-14})});
            test.expect_structs(2);
            EXPECT_EQ(test.numbers, (std::array<double, 15>{-1, -2, -3, 4, 5, 6.5, 7.5, 8.5, 9.5, 10.5, 11.5, -12, 13.5, -14, 0}));
        }

        {
            SCOPED_TRACE("variable arguments");
            struct_test<type> test(floating_point_type);
            call(reinterpret_cast<uint64_t>(store_variable), {.parameters = {address, address, number, test.parameter(), number, test.parameter(), number}, .first_variable_argument = 3}, {to_bits(test.structs.data()), to_bits(test.numbers.data()), to_bits(int32_t{2}), to_bits(&test.values[0]), to_bits(int32_t{-7}), to_bits(&test.values[1]), to_bits(int32_t{8})});
            test.expect_structs(2);
            EXPECT_EQ(test.numbers[0], -7);
            EXPECT_EQ(test.numbers[1], 8);
        }
    }
}

#define TEST_STRUCT(name, floating_point_type) \
    TEST(c_struct_calls, name) { \
        test_struct<name>(floating_point_type, &store_##name, &return_##name, &store_after_registers_##name, &store_variable_##name); \
    }

TEST_STRUCT(bytes_1, std::nullopt)
TEST_STRUCT(bytes_2, std::nullopt)
TEST_STRUCT(bytes_3, std::nullopt)
TEST_STRUCT(bytes_4, std::nullopt)
TEST_STRUCT(bytes_5, std::nullopt)
TEST_STRUCT(bytes_6, std::nullopt)
TEST_STRUCT(bytes_7, std::nullopt)
TEST_STRUCT(bytes_8, std::nullopt)
TEST_STRUCT(bytes_12, std::nullopt)
TEST_STRUCT(bytes_16, std::nullopt)
TEST_STRUCT(bytes_17, std::nullopt)
TEST_STRUCT(bytes_24, std::nullopt)
TEST_STRUCT(f32_1, machine_type::f32)
TEST_STRUCT(f32_2, machine_type::f32)
TEST_STRUCT(f32_3, machine_type::f32)
TEST_STRUCT(f32_4, machine_type::f32)
TEST_STRUCT(f32_5, machine_type::f32)
TEST_STRUCT(f64_1, machine_type::f64)
TEST_STRUCT(f64_2, machine_type::f64)
TEST_STRUCT(f64_3, machine_type::f64)
TEST_STRUCT(f64_4, machine_type::f64)
TEST_STRUCT(f64_5, machine_type::f64)
TEST_STRUCT(mixed_8, std::nullopt)
TEST_STRUCT(mixed_12, std::nullopt)
TEST_STRUCT(mixed_16, std::nullopt)
TEST_STRUCT(mixed_floats, std::nullopt)

TEST(c_struct_calls, empty_struct_is_not_passed) {
    std::array<double, 15> numbers{};
    const c_call_parameter empty{.type = machine_type::i64, .is_signed = true, .structure = c_call_struct{}};
    const auto address = create_parameter<int64_t *>();
    //the second function gives no result, so nothing may be stored
    call(reinterpret_cast<uint64_t>(&store_bytes_1), {.parameters = {address, empty, address, {.type = machine_type::i64, .is_signed = true, .structure = c_call_struct{.size = 1}}, empty, create_parameter<int8_t>()}, .result_structure = c_call_struct{}}, {to_bits(numbers.data() + 1), 0, to_bits(numbers.data()), to_bits("a"), 0, to_bits(int8_t{-9})}, 0);

    EXPECT_EQ(numbers[0], -9);
}

TEST(c_struct_calls, struct_counts_as_4_values) {
    const auto call_with = [](const size_t struct_count, const size_t other_count, const std::optional<c_call_struct> &result) {
        c_call_signature signature{.parameters = std::vector<c_call_parameter>(struct_count, {.type = machine_type::i64, .is_signed = true, .structure = c_call_struct{.size = 1}}), .result_structure = result};
        signature.parameters.resize(struct_count + other_count);

        generated_code([&](const generated_code &generated) {
            const auto value = generated.create(machine_type::i64);
            generated.code.values.constant(value, 0);
            generated.code.c_calls.call_c(generated.arguments, signature, std::vector(signature.parameters.size(), value), value);
        });
    };

    EXPECT_NO_THROW(call_with(8, 0, std::nullopt));
    EXPECT_NO_THROW(call_with(7, 0, c_call_struct{.size = 24}));
    EXPECT_THROW(call_with(8, 1, std::nullopt), shade::backend_exception);
    EXPECT_THROW(call_with(7, 1, c_call_struct{.size = 24}), shade::backend_exception);
}
