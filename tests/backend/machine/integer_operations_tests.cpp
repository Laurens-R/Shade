//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/targets/native/machine/integer_operations.hpp>
#include <compiler/backend/targets/native/machine/machine_code.hpp>
#include <compiler/backend/targets/native/machine/machine_constant.hpp>
#include <compiler/backend/targets/native/machine/machine_register.hpp>

#include "generated_code.hpp"

using shade::integer_operations;
using shade::machine_register;

namespace {
    using binary_operation = void (integer_operations::*)(machine_register, machine_register, machine_register) const;
    using unary_operation = void (integer_operations::*)(machine_register, machine_register) const;

    template <typename type>
    constexpr uint32_t bit_count = sizeof(type) * 8;

    template <typename type>
    std::vector<type> get_edge_values() {
        constexpr uint64_t highest_bit = uint64_t{1} << (bit_count<type> - 1);

        return {
            static_cast<type>(0),
            static_cast<type>(1),
            static_cast<type>(2),
            static_cast<type>(7),
            static_cast<type>(~uint64_t{0}),
            static_cast<type>(~uint64_t{0} - 1),
            static_cast<type>(~uint64_t{0} - 6),
            static_cast<type>(highest_bit),
            static_cast<type>(highest_bit + 1),
            static_cast<type>(highest_bit - 1),
            static_cast<type>(0x5A3C'9E17'2B64'D3A5),
            static_cast<type>(0x1234'5678'9ABC'DE3B)
        };
    }

    template <typename type>
    std::vector<type> get_divisors() {
        auto values = get_edge_values<type>();
        std::erase(values, static_cast<type>(0));

        return values;
    }

    template <typename type>
    std::vector<type> get_shift_counts() {
        auto values = get_edge_values<type>();

        for (const uint32_t count : {bit_count<type> - 1, bit_count<type>, bit_count<type> + 1, bit_count<type> * 2 + 3}) {
            values.push_back(static_cast<type>(count));
        }

        return values;
    }

    /// Compares two numbers. An error message would show an `int8_t` as a character, so both are made larger.
    template <typename type>
    void expect_number(const uint64_t result, const type expected) {
        EXPECT_EQ(+from_result<type>(result), +expected);
    }

    /// Tests all pairs of an edge value and one of the right operands, with each way to share registers.
    template <typename type>
    void expect_binary(const binary_operation operation, const std::vector<type> &right_values, const auto &calculate) {
        constexpr auto register_type = get_machine_type<type>();

        generated_code code([operation](generated_code &code) {
            const auto left = code.argument(0, register_type);
            const auto right = code.argument(1, register_type);
            const auto result = code.create(register_type);
            const auto same_as_left = code.create(register_type);
            const auto same_as_right = code.create(register_type);
            code.code.values.copy(same_as_left, left);
            code.code.values.copy(same_as_right, right);
            (code.code.integers.*operation)(result, left, right);
            (code.code.integers.*operation)(same_as_left, same_as_left, right);
            (code.code.integers.*operation)(same_as_right, left, same_as_right);
            code.store_result(0, result);
            code.store_result(1, same_as_left);
            code.store_result(2, same_as_right);
            code.store_result(3, left);
            code.store_result(4, right);
        });

        for (const auto left : get_edge_values<type>()) {
            for (const auto right : right_values) {
                SCOPED_TRACE(testing::Message() << bit_count<type> << " bits, operands " << +left << " and " << +right);
                const type expected = calculate(left, right);
                const auto results = code.run({to_argument(left), to_argument(right)}, 5);

                expect_number(results[0], expected);
                expect_number(results[1], expected);
                expect_number(results[2], expected);
                expect_number(results[3], left);
                expect_number(results[4], right);
            }
        }

        generated_code code_with_one_register([operation](generated_code &code) {
            const auto operand = code.argument(0, register_type);
            const auto result = code.create(register_type);
            (code.code.integers.*operation)(result, operand, operand);
            code.store_result(0, result);
            code.store_result(1, operand);
            (code.code.integers.*operation)(operand, operand, operand);
            code.store_result(2, operand);
        });

        //the operand is also the right one, so it must be a valid divisor
        for (const auto operand : right_values) {
            SCOPED_TRACE(testing::Message() << bit_count<type> << " bits, both operands " << +operand);
            const type expected = calculate(operand, operand);
            const auto results = code_with_one_register.run({to_argument(operand)}, 3);

            expect_number(results[0], expected);
            expect_number(results[1], operand);
            expect_number(results[2], expected);
        }
    }

    template <typename type>
    void expect_unary(const unary_operation operation, const auto &calculate) {
        constexpr auto register_type = get_machine_type<type>();

        generated_code code([operation](generated_code &code) {
            const auto operand = code.argument(0, register_type);
            const auto result = code.create(register_type);
            (code.code.integers.*operation)(result, operand);
            code.store_result(0, result);
            code.store_result(1, operand);
            (code.code.integers.*operation)(operand, operand);
            code.store_result(2, operand);
        });

        for (const auto operand : get_edge_values<type>()) {
            SCOPED_TRACE(testing::Message() << bit_count<type> << " bits, operand " << +operand);
            const type expected = calculate(operand);
            const auto results = code.run({to_argument(operand)}, 3);

            expect_number(results[0], expected);
            expect_number(results[1], operand);
            expect_number(results[2], expected);
        }
    }

    /// Calls the test with a value of each type, from which it gets the type.
    template <typename... types>
    void for_types(const auto &test) {
        (test(types{}), ...);
    }

    void for_signed_types(const auto &test) {
        for_types<int8_t, int16_t, int32_t, int64_t>(test);
    }

    void for_unsigned_types(const auto &test) {
        for_types<uint8_t, uint16_t, uint32_t, uint64_t>(test);
    }

    /// Tests an operation that is the same for signed and unsigned numbers. It is calculated with 64 bits without a sign, which wraps around and has the same lowest bits.
    void expect_wrapping_binary(const binary_operation operation, const auto &calculate) {
        const auto test = [&]<typename type>(type) {
            expect_binary<type>(operation, get_edge_values<type>(), [&](const type left, const type right) {
                return static_cast<type>(calculate(static_cast<uint64_t>(left), static_cast<uint64_t>(right)));
            });
        };

        for_signed_types(test);
        for_unsigned_types(test);
    }

    void expect_wrapping_unary(const unary_operation operation, const auto &calculate) {
        const auto test = [&]<typename type>(type) {
            expect_unary<type>(operation, [&](const type operand) {
                return static_cast<type>(calculate(static_cast<uint64_t>(operand)));
            });
        };

        for_signed_types(test);
        for_unsigned_types(test);
    }

    template <typename type>
    type calculate_quotient(const type left, const type right) {
        if constexpr (std::numeric_limits<type>::is_signed) {
            //the smallest number divided by -1 is undefined in C++
            if (right == -1) {
                return static_cast<type>(uint64_t{0} - static_cast<uint64_t>(left));
            }
        }

        return static_cast<type>(left / right);
    }

    template <typename type>
    type calculate_remainder(const type left, const type right) {
        if constexpr (std::numeric_limits<type>::is_signed) {
            if (right == -1) {
                return 0;
            }
        }

        return static_cast<type>(left % right);
    }

    template <typename type>
    uint32_t get_position_count(const type right) {
        return static_cast<uint32_t>(static_cast<uint64_t>(right) % bit_count<type>);
    }

    template <typename type>
    void expect_smallest_divided_by_minus_one() {
        constexpr auto register_type = get_machine_type<type>();

        generated_code code([](generated_code &code) {
            const auto left = code.argument(0, register_type);
            const auto right = code.argument(1, register_type);
            const auto quotient = code.create(register_type);
            const auto remainder = code.create(register_type);
            code.code.integers.divide_signed(quotient, left, right);
            code.code.integers.remainder_signed(remainder, left, right);
            code.store_result(0, quotient);
            code.store_result(1, remainder);
        });
        const auto results = code.run({to_argument(std::numeric_limits<type>::min()), to_argument(static_cast<type>(-1))}, 2);

        expect_number(results[0], std::numeric_limits<type>::min());
        expect_number(results[1], static_cast<type>(0));
    }

    /// Tests divisions and shifts, which can need fixed registers, while more values are in use than there are real registers.
    template <typename type>
    void expect_many_live_values(const binary_operation divide, const binary_operation get_remainder) {
        constexpr auto register_type = get_machine_type<type>();
        constexpr size_t pair_count = 24;
        const auto left_values = get_edge_values<type>();
        const auto right_values = get_divisors<type>();

        generated_code code([divide, get_remainder](generated_code &code) {
            std::vector<machine_register> operands;
            std::vector<machine_register> results;

            for (size_t index = 0; index < pair_count * 2; ++index) {
                operands.push_back(code.argument(index, register_type));
            }

            for (size_t index = 0; index < pair_count; ++index) {
                const auto left = operands[index * 2];
                const auto right = operands[index * 2 + 1];

                for (const auto operation : {divide, get_remainder, &integer_operations::shift_left}) {
                    const auto result = code.create(register_type);
                    (code.code.integers.*operation)(result, left, right);
                    results.push_back(result);
                }
            }

            //everything is only stored at the end, so that all values stay in use until then
            results.insert(results.end(), operands.begin(), operands.end());

            for (size_t index = 0; index < results.size(); ++index) {
                code.store_result(index, results[index]);
            }
        });
        std::vector<type> operands;
        std::vector<uint64_t> arguments;

        for (size_t index = 0; index < pair_count; ++index) {
            operands.push_back(left_values[index % left_values.size()]);
            operands.push_back(right_values[index % right_values.size()]);
        }

        for (const auto operand : operands) {
            arguments.push_back(to_argument(operand));
        }

        const auto results = code.run(arguments, pair_count * 5);

        for (size_t index = 0; index < pair_count; ++index) {
            const auto left = operands[index * 2];
            const auto right = operands[index * 2 + 1];
            SCOPED_TRACE(testing::Message() << bit_count<type> << " bits, operands " << +left << " and " << +right);

            expect_number(results[index * 3], calculate_quotient(left, right));
            expect_number(results[index * 3 + 1], calculate_remainder(left, right));
            expect_number(results[index * 3 + 2], static_cast<type>(static_cast<uint64_t>(left) << get_position_count(right)));
            expect_number(results[pair_count * 3 + index * 2], left);
            expect_number(results[pair_count * 3 + index * 2 + 1], right);
        }
    }
}

TEST(integer_operations, add) {
    expect_wrapping_binary(&integer_operations::add, [](const uint64_t left, const uint64_t right) {
        return left + right;
    });
}

TEST(integer_operations, subtract) {
    expect_wrapping_binary(&integer_operations::subtract, [](const uint64_t left, const uint64_t right) {
        return left - right;
    });
}

TEST(integer_operations, multiply) {
    expect_wrapping_binary(&integer_operations::multiply, [](const uint64_t left, const uint64_t right) {
        return left * right;
    });
}

TEST(integer_operations, negate) {
    expect_wrapping_unary(&integer_operations::negate, [](const uint64_t operand) {
        return uint64_t{0} - operand;
    });
}

TEST(integer_operations, divide_signed) {
    for_signed_types([]<typename type>(type) {
        expect_binary<type>(&integer_operations::divide_signed, get_divisors<type>(), calculate_quotient<type>);
    });
}

TEST(integer_operations, divide_unsigned) {
    for_unsigned_types([]<typename type>(type) {
        expect_binary<type>(&integer_operations::divide_unsigned, get_divisors<type>(), calculate_quotient<type>);
    });
}

TEST(integer_operations, remainder_signed) {
    for_signed_types([]<typename type>(type) {
        expect_binary<type>(&integer_operations::remainder_signed, get_divisors<type>(), calculate_remainder<type>);
    });
}

TEST(integer_operations, remainder_unsigned) {
    for_unsigned_types([]<typename type>(type) {
        expect_binary<type>(&integer_operations::remainder_unsigned, get_divisors<type>(), calculate_remainder<type>);
    });
}

TEST(integer_operations, smallest_divided_by_minus_one) {
    for_signed_types([]<typename type>(type) {
        expect_smallest_divided_by_minus_one<type>();
    });
}

TEST(integer_operations, many_live_values) {
    for_signed_types([]<typename type>(type) {
        expect_many_live_values<type>(&integer_operations::divide_signed, &integer_operations::remainder_signed);
    });
    for_unsigned_types([]<typename type>(type) {
        expect_many_live_values<type>(&integer_operations::divide_unsigned, &integer_operations::remainder_unsigned);
    });
}

TEST(integer_operations, bitwise_and) {
    expect_wrapping_binary(&integer_operations::bitwise_and, [](const uint64_t left, const uint64_t right) {
        return left & right;
    });
}

TEST(integer_operations, bitwise_or) {
    expect_wrapping_binary(&integer_operations::bitwise_or, [](const uint64_t left, const uint64_t right) {
        return left | right;
    });
}

TEST(integer_operations, bitwise_xor) {
    expect_wrapping_binary(&integer_operations::bitwise_xor, [](const uint64_t left, const uint64_t right) {
        return left ^ right;
    });
}

TEST(integer_operations, bitwise_not) {
    expect_wrapping_unary(&integer_operations::bitwise_not, [](const uint64_t operand) {
        return ~operand;
    });
}

TEST(integer_operations, shift_left) {
    const auto test = []<typename type>(type) {
        expect_binary<type>(&integer_operations::shift_left, get_shift_counts<type>(), [](const type left, const type right) {
            return static_cast<type>(static_cast<uint64_t>(left) << get_position_count(right));
        });
    };

    for_signed_types(test);
    for_unsigned_types(test);
}

TEST(integer_operations, shift_right_signed) {
    for_signed_types([]<typename type>(type) {
        expect_binary<type>(&integer_operations::shift_right_signed, get_shift_counts<type>(), [](const type left, const type right) {
            return static_cast<type>(left >> get_position_count(right));
        });
    });
}

TEST(integer_operations, shift_right_unsigned) {
    for_unsigned_types([]<typename type>(type) {
        expect_binary<type>(&integer_operations::shift_right_unsigned, get_shift_counts<type>(), [](const type left, const type right) {
            return static_cast<type>(left >> get_position_count(right));
        });
    });
}

TEST(integer_operations, add_and_subtract_a_constant) {
    for_types<uint8_t, uint16_t, uint32_t, uint64_t>([]<typename type>(type) {
        constexpr auto register_type = get_machine_type<type>();
        auto constants = get_edge_values<type>();

        //these are around the limits of what fits in an instruction of ARM64 and x64
        for (const uint64_t constant : std::vector<uint64_t>{127, 128, 4095, 4096, 4097, 0xFF'F000, 0xFF'F001, 0x100'0000, 0x7FFF'FFFF, 0x8000'0000, 0xFFFF'FFFF, 0x1'0000'0000, ~uint64_t{0x7FFF'FFFF}, ~uint64_t{0x8000'0000}}) {
            constants.push_back(static_cast<type>(constant));
        }

        for (const auto constant : constants) {
            //the bits that the type does not have do not count
            const shade::machine_constant right{to_argument(constant)};
            generated_code code([right](generated_code &code) {
                const auto left = code.argument(0, register_type);
                const auto result = code.create(register_type);
                code.code.integers.add(result, left, right);
                code.store_result(0, result);
                code.code.integers.subtract(result, left, right);
                code.store_result(1, result);
                code.store_result(2, left);
                code.code.integers.add(left, left, right);
                code.store_result(3, left);
            });

            for (const auto left : get_edge_values<type>()) {
                SCOPED_TRACE(testing::Message() << bit_count<type> << " bits, " << +left << " and " << +constant);
                const auto results = code.run({to_argument(left)}, 4);

                expect_number(results[0], static_cast<type>(left + constant));
                expect_number(results[1], static_cast<type>(left - constant));
                expect_number(results[2], left);
                expect_number(results[3], static_cast<type>(left + constant));
            }
        }
    });
}
