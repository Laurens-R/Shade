//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/targets/native/machine/float_operations.hpp>
#include <compiler/backend/targets/native/machine/machine_register.hpp>
#include <compiler/backend/targets/native/machine/machine_type.hpp>

#include "generated_code.hpp"

using shade::float_operations;
using shade::machine_register;
using shade::machine_type;

namespace {
    using binary_operation = void (float_operations::*)(machine_register, machine_register, machine_register) const;

    constexpr machine_type types_across_call[] = {machine_type::f32, machine_type::f64, machine_type::i32, machine_type::i64};

    template <typename type>
    std::vector<type> get_values() {
        using limits = std::numeric_limits<type>;

        std::vector<type> values;

        for (const type value : {type{0}, type{0.1}, type{0.5}, type{1}, type{1.5}, type{2.5}, type{3}, type{1e10}, std::nextafter(type{1}, type{2}), limits::min(), limits::denorm_min(), limits::min() - limits::denorm_min(), limits::max(), limits::infinity(), limits::quiet_NaN()}) {
            values.push_back(value);
            values.push_back(-value);
        }

        return values;
    }

    /// The sign and the content of NaN differ for each processor.
    template <typename type>
    void expect_same_number(const uint64_t actual, const type expected) {
        if (std::isnan(expected)) {
            EXPECT_TRUE(std::isnan(from_result<type>(actual)));
        } else {
            EXPECT_EQ(to_argument(from_result<type>(actual)), to_argument(expected));
        }
    }

    template <typename type>
    void check_binary(const binary_operation operation, const auto &calculate) {
        constexpr auto number_type = get_machine_type<type>();
        generated_code generated([operation](generated_code &code) {
            const auto &floats = code.code.floats;
            const auto left = code.argument(0, number_type);
            const auto right = code.argument(1, number_type);
            const auto result = code.create(number_type);
            (floats.*operation)(result, left, right);
            code.store_result(0, result);

            const auto left_and_result = code.argument(0, number_type);
            (floats.*operation)(left_and_result, left_and_result, right);
            code.store_result(1, left_and_result);

            const auto right_and_result = code.argument(1, number_type);
            (floats.*operation)(right_and_result, left, right_and_result);
            code.store_result(2, right_and_result);

            const auto all_the_same = code.argument(0, number_type);
            (floats.*operation)(all_the_same, all_the_same, all_the_same);
            code.store_result(3, all_the_same);

            code.store_result(4, left);
            code.store_result(5, right);
        });

        for (const auto left : get_values<type>()) {
            for (const auto right : get_values<type>()) {
                SCOPED_TRACE(testing::Message() << left << " and " << right);
                const auto results = generated.run({to_argument(left), to_argument(right)}, 6);
                const type expected = calculate(left, right);

                expect_same_number(results[0], expected);
                expect_same_number(results[1], expected);
                expect_same_number(results[2], expected);
                expect_same_number<type>(results[3], calculate(left, left));
                EXPECT_EQ(to_argument(from_result<type>(results[4])), to_argument(left));
                EXPECT_EQ(to_argument(from_result<type>(results[5])), to_argument(right));
            }
        }
    }

    template <typename type>
    void check_negate() {
        constexpr auto number_type = get_machine_type<type>();
        constexpr uint64_t sign = uint64_t{1} << (sizeof(type) * 8 - 1);
        generated_code generated([](generated_code &code) {
            const auto value = code.argument(0, number_type);
            const auto result = code.create(number_type);
            code.code.floats.negate(result, value);
            code.store_result(0, result);
            code.store_result(1, value);
            code.code.floats.negate(value, value);
            code.store_result(2, value);
        });

        for (const auto value : get_values<type>()) {
            const auto results = generated.run({to_argument(value)}, 3);

            EXPECT_EQ(to_argument(from_result<type>(results[0])), to_argument(value) ^ sign) << value;
            EXPECT_EQ(to_argument(from_result<type>(results[1])), to_argument(value)) << value;
            EXPECT_EQ(to_argument(from_result<type>(results[2])), to_argument(value) ^ sign) << value;
        }
    }

    template <typename type>
    void check_multiply_and_add_are_separate() {
        constexpr auto number_type = get_machine_type<type>();
        generated_code generated([](generated_code &code) {
            const auto left = code.argument(0, number_type);
            const auto right = code.argument(1, number_type);
            const auto product = code.create(number_type);
            const auto sum = code.create(number_type);
            const auto difference = code.create(number_type);
            code.code.floats.multiply(product, left, left);
            code.code.floats.add(sum, product, right);
            code.store_result(0, sum);
            code.code.floats.negate(right, right);
            code.code.floats.subtract(difference, right, product);
            code.store_result(1, difference);
        });

        //the lowest bit of the exact square is lost when the product is rounded
        const type distance = std::ldexp(type{1}, -(std::numeric_limits<type>::digits + 1) / 2);
        const type value = 1 + distance;
        const type rounded_square = 1 + 2 * distance;
        ASSERT_NE(std::fma(value, value, -rounded_square), type{0});

        const auto results = generated.run({to_argument(value), to_argument(-rounded_square)}, 2);

        EXPECT_EQ(from_result<type>(results[0]), type{0});
        EXPECT_EQ(from_result<type>(results[1]), type{0});
    }

    template <typename type>
    void check_many_values() {
        constexpr auto number_type = get_machine_type<type>();
        constexpr size_t count = 40;
        generated_code generated([](generated_code &code) {
            std::vector<machine_register> values;
            std::vector<machine_register> sums;
            std::vector<machine_register> negated_values;

            for (size_t index = 0; index < count; index++) {
                values.push_back(code.argument(index, number_type));
            }

            for (size_t index = 0; index < count; index++) {
                sums.push_back(code.create(number_type));
                negated_values.push_back(code.create(number_type));
                code.code.floats.add(sums[index], values[index], values[count - 1 - index]);
                code.code.floats.negate(negated_values[index], values[index]);
            }

            for (size_t index = 0; index < count; index++) {
                code.store_result(index, sums[index]);
                code.store_result(count + index, negated_values[index]);
            }
        });
        std::vector<uint64_t> arguments;

        for (size_t index = 0; index < count; index++) {
            arguments.push_back(to_argument(static_cast<type>(index * index)));
        }

        const auto results = generated.run(arguments, 2 * count);

        for (size_t index = 0; index < count; index++) {
            const size_t other = count - 1 - index;

            EXPECT_EQ(from_result<type>(results[index]), static_cast<type>(index * index + other * other));
            EXPECT_EQ(from_result<type>(results[count + index]), -static_cast<type>(index * index));
        }
    }

    template <typename type>
    void check_values_stay_alive_across_remainder() {
        constexpr size_t count = 48;
        generated_code generated([](generated_code &code) {
            std::vector<machine_register> values;

            for (size_t index = 0; index < count; index++) {
                values.push_back(code.argument(index + 2, types_across_call[index % 4]));
            }

            const auto result = code.create(get_machine_type<type>());
            code.code.floats.remainder(result, code.argument(0, result.type), code.argument(1, result.type));
            code.store_result(0, result);

            for (size_t index = 0; index < count; index++) {
                code.store_result(index + 1, values[index]);
            }
        });
        std::vector arguments{to_argument(type{-7.5}), to_argument(type{2})};

        for (size_t index = 0; index < count; index++) {
            arguments.push_back(0x4010'0000'4020'0000 + index);
        }

        const auto results = generated.run(arguments, count + 1);
        EXPECT_EQ(from_result<type>(results[0]), type{-1.5});

        for (size_t index = 0; index < count; index++) {
            const bool has_all_bits = shade::get_bit_count(types_across_call[index % 4]) == 64;

            EXPECT_EQ(results[index + 1], has_all_bits ? arguments[index + 2] : arguments[index + 2] & 0xFFFF'FFFF) << index;
        }
    }
}

TEST(float_operations, add) {
    const auto calculate = [](const auto left, const auto right) {
        return left + right;
    };

    check_binary<float>(&float_operations::add, calculate);
    check_binary<double>(&float_operations::add, calculate);
}

TEST(float_operations, subtract) {
    const auto calculate = [](const auto left, const auto right) {
        return left - right;
    };

    check_binary<float>(&float_operations::subtract, calculate);
    check_binary<double>(&float_operations::subtract, calculate);
}

TEST(float_operations, multiply) {
    const auto calculate = [](const auto left, const auto right) {
        return left * right;
    };

    check_binary<float>(&float_operations::multiply, calculate);
    check_binary<double>(&float_operations::multiply, calculate);
}

TEST(float_operations, divide) {
    const auto calculate = [](const auto left, const auto right) {
        return left / right;
    };

    check_binary<float>(&float_operations::divide, calculate);
    check_binary<double>(&float_operations::divide, calculate);
}

TEST(float_operations, remainder) {
    const auto calculate = [](const auto left, const auto right) {
        return std::fmod(left, right);
    };

    check_binary<float>(&float_operations::remainder, calculate);
    check_binary<double>(&float_operations::remainder, calculate);
}

TEST(float_operations, negate) {
    check_negate<float>();
    check_negate<double>();
}

TEST(float_operations, multiply_and_add_are_separate) {
    check_multiply_and_add_are_separate<float>();
    check_multiply_and_add_are_separate<double>();
}

TEST(float_operations, many_values_at_the_same_time) {
    check_many_values<float>();
    check_many_values<double>();
}

TEST(float_operations, values_stay_alive_across_remainder) {
    check_values_stay_alive_across_remainder<float>();
    check_values_stay_alive_across_remainder<double>();
}
