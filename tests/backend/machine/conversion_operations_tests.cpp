//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/targets/native/machine/conversion_operations.hpp>
#include <compiler/backend/targets/native/machine/machine_register.hpp>

#include "generated_code.hpp"

using shade::conversion_operations;
using shade::machine_register;

namespace {
    using conversion = void (conversion_operations::*)(machine_register, machine_register) const;

    /// The numbers and what they become.
    template <typename target, typename source>
    using expected_values = std::vector<std::pair<source, target>>;

    /// Runs one conversion for many values.
    template <typename target, typename source>
    void check_values(const conversion operation, const expected_values<target, source> &values) {
        generated_code generated([operation](generated_code &code) {
            const auto value = code.argument(0, get_machine_type<source>());
            const auto result = code.create(get_machine_type<target>());
            (code.code.conversions.*operation)(result, value);
            code.store_result(0, result);
            code.store_result(1, value);
        });

        for (const auto &[value, expected] : values) {
            SCOPED_TRACE(testing::Message() << std::hexfloat << +value << " to " << sizeof(target) << " bytes");
            const auto results = generated.run({to_argument(value)}, 2);

            if constexpr (std::is_floating_point_v<target>) {
                if (std::isnan(expected)) {
                    EXPECT_TRUE(std::isnan(from_result<target>(results[0])));
                } else {
                    EXPECT_EQ(to_argument(from_result<target>(results[0])), to_argument(expected));
                }
            } else {
                EXPECT_EQ(+from_result<target>(results[0]), +expected);
            }

            EXPECT_EQ(to_argument(from_result<source>(results[1])), to_argument(value));
        }
    }

    /// Compares a conversion with a calculation in C++.
    template <typename target, typename source>
    void check_calculation(const conversion operation, const std::vector<source> &values, const auto &calculate) {
        expected_values<target, source> expected;

        for (const auto value : values) {
            expected.emplace_back(value, calculate(value));
        }

        check_values<target, source>(operation, expected);
    }

    template <typename type>
    std::vector<type> get_integers() {
        using limits = std::numeric_limits<type>;

        std::vector<type> values{0, 1, 2, 3, static_cast<type>(-1), static_cast<type>(-2), limits::min(), static_cast<type>(limits::min() + 1), limits::max(), static_cast<type>(limits::max() - 1), static_cast<type>(limits::max() / 2), static_cast<type>(limits::max() / 2 + 1), static_cast<type>(limits::max() / 2 + 2)};

        if constexpr (sizeof(type) >= 4) {
            for (const type value : {type{(1 << 24) - 1}, type{1 << 24}, type{(1 << 24) + 1}, type{(1 << 24) + 3}, type{(1 << 25) + 2}, type{(1 << 25) + 3}}) {
                values.push_back(value);
                values.push_back(static_cast<type>(0 - value));
            }
        }

        if constexpr (sizeof(type) == 8) {
            for (const int shift : {24, 31, 32, 53, 54, 61, 62}) {
                const type power = type{1} << shift;

                //around the power, and around halfway to the next f32 and f64
                for (const type distance : {type{0}, static_cast<type>(power >> 24), static_cast<type>(power >> 53), static_cast<type>(3 * (power >> 24)), static_cast<type>(3 * (power >> 53))}) {
                    for (const type value : {static_cast<type>(power + distance - 1), static_cast<type>(power + distance), static_cast<type>(power + distance + 1)}) {
                        values.push_back(value);
                        values.push_back(static_cast<type>(0 - value));
                    }
                }
            }
        }

        return values;
    }

    template <typename type>
    std::vector<type> get_floats() {
        using limits = std::numeric_limits<type>;

        std::vector<type> values;

        const auto add = [&values](const type value) {
            for (const type number : {value, std::nextafter(value, limits::infinity()), std::nextafter(value, -limits::infinity())}) {
                values.push_back(number);
                values.push_back(-number);
            }
        };

        for (const type value : {type{0}, type{0.4}, type{0.5}, type{1}, type{1.5}, type{2.5}, type{3.5}, type{1e10}, type{1e19}, type{1e30}, limits::min(), limits::max(), limits::infinity()}) {
            add(value);
        }

        //the limits of all integer types, and from where on every number is an integer
        for (const int exponent : {7, 8, 15, 16, 22, 23, 24, 31, 32, 51, 52, 53, 62, 63, 64}) {
            for (const type distance : {type{-1.5}, type{-1}, type{-0.5}, type{0}, type{0.5}, type{1}, type{1.5}}) {
                add(std::ldexp(type{1}, exponent) + distance);
            }
        }

        values.push_back(limits::quiet_NaN());
        values.push_back(-limits::quiet_NaN());

        return values;
    }

    template <typename target, typename source>
    target convert_to_integer(const source value) {
        using limits = std::numeric_limits<target>;

        if (std::isnan(value)) {
            return 0;
        }

        const source rounded = std::nearbyint(value);

        //the largest integer itself does not always fit in the floating-point type
        if (rounded >= std::ldexp(source{1}, limits::digits)) {
            return limits::max();
        }

        if (rounded < static_cast<source>(limits::min())) {
            return limits::min();
        }

        return static_cast<target>(rounded);
    }

    template <typename target, typename source>
    void check_cast(const conversion operation, const std::vector<source> &values) {
        check_calculation<target, source>(operation, values, [](const source value) {
            return static_cast<target>(value);
        });
    }

    template <typename source, typename... targets>
    void check_integer_casts(const conversion operation) {
        (check_cast<targets, source>(operation, get_integers<source>()), ...);
    }

    template <typename... sources>
    void check_integers_to_float(const conversion operation) {
        (check_integer_casts<sources, float, double>(operation), ...);
    }

    template <typename... targets>
    void check_floats_to_integer(const conversion operation) {
        (check_calculation<targets, float>(operation, get_floats<float>(), convert_to_integer<targets, float>), ...);
        (check_calculation<targets, double>(operation, get_floats<double>(), convert_to_integer<targets, double>), ...);
    }

    /// Does a conversion for so many values that they do not fit in real registers.
    template <typename target, typename source>
    void check_many_values(const conversion operation) {
        constexpr size_t count = 40;
        generated_code generated([operation](generated_code &code) {
            std::vector<machine_register> values;
            std::vector<machine_register> converted_values;

            for (size_t index = 0; index < count; index++) {
                values.push_back(code.argument(index, get_machine_type<source>()));
            }

            for (const auto value : values) {
                converted_values.push_back(code.create(get_machine_type<target>()));
                (code.code.conversions.*operation)(converted_values.back(), value);
            }

            for (size_t index = 0; index < count; index++) {
                code.store_result(index, converted_values[index]);
                code.store_result(count + index, values[index]);
            }
        });
        std::vector<uint64_t> arguments;

        for (size_t index = 0; index < count; index++) {
            arguments.push_back(to_argument(static_cast<source>(3 * index)));
        }

        const auto results = generated.run(arguments, 2 * count);

        for (size_t index = 0; index < count; index++) {
            EXPECT_EQ(+from_result<target>(results[index]), +static_cast<target>(3 * index));
            EXPECT_EQ(+from_result<source>(results[count + index]), +static_cast<source>(3 * index));
        }
    }

    constexpr float infinity_f32 = std::numeric_limits<float>::infinity();
    constexpr double infinity_f64 = std::numeric_limits<double>::infinity();
    constexpr float nan_f32 = std::numeric_limits<float>::quiet_NaN();
    constexpr double nan_f64 = std::numeric_limits<double>::quiet_NaN();
}

TEST(conversion_operations, extend_signed) {
    check_integer_casts<int8_t, int16_t, int32_t, int64_t>(&conversion_operations::extend_signed);
    check_integer_casts<int16_t, int32_t, int64_t>(&conversion_operations::extend_signed);
    check_integer_casts<int32_t, int64_t>(&conversion_operations::extend_signed);
}

TEST(conversion_operations, extend_unsigned) {
    check_integer_casts<uint8_t, uint16_t, uint32_t, uint64_t>(&conversion_operations::extend_unsigned);
    check_integer_casts<uint16_t, uint32_t, uint64_t>(&conversion_operations::extend_unsigned);
    check_integer_casts<uint32_t, uint64_t>(&conversion_operations::extend_unsigned);
}

TEST(conversion_operations, truncate) {
    check_integer_casts<uint64_t, uint32_t, uint16_t, uint8_t>(&conversion_operations::truncate);
    check_integer_casts<uint32_t, uint16_t, uint8_t>(&conversion_operations::truncate);
    check_integer_casts<uint16_t, uint8_t>(&conversion_operations::truncate);
}

TEST(conversion_operations, signed_to_float) {
    check_integers_to_float<int8_t, int16_t, int32_t, int64_t>(&conversion_operations::signed_to_float);
}

TEST(conversion_operations, unsigned_to_float) {
    check_integers_to_float<uint8_t, uint16_t, uint32_t, uint64_t>(&conversion_operations::unsigned_to_float);
}

TEST(conversion_operations, signed_to_float_rounds_once) {
    //as an f64, the first two would lose the 1 and then be exactly halfway
    check_values<float, int64_t>(&conversion_operations::signed_to_float, {
        {0x4000'0040'0000'0001, 0x1.000002p62F},
        {-0x4000'0040'0000'0001, -0x1.000002p62F},
        {0x4000'0040'0000'0000, 0x1p62F},
        {0x4000'00C0'0000'0000, 0x1.000004p62F},
        {0x7FFF'FFFF'FFFF'FFFF, 0x1p63F},
        {(1 << 24) + 1, 0x1p24F},
        {(1 << 24) + 3, 0x1.000004p24F}
    });
    check_values<double, int64_t>(&conversion_operations::signed_to_float, {
        {(int64_t{1} << 53) + 1, 0x1p53},
        {(int64_t{1} << 53) + 3, 0x1.0000000000002p53},
        {-(int64_t{1} << 53) - 1, -0x1p53}
    });
}

TEST(conversion_operations, unsigned_to_float_rounds_once) {
    check_values<float, uint64_t>(&conversion_operations::unsigned_to_float, {
        {0x4000'0040'0000'0001, 0x1.000002p62F},
        {0x8000'0080'0000'0000, 0x1p63F},
        {0x8000'0080'0000'0001, 0x1.000002p63F},
        {0x8000'0180'0000'0000, 0x1.000004p63F},
        {0x8000'017F'FFFF'FFFF, 0x1.000002p63F},
        {0xFFFF'FF7F'FFFF'FFFF, 0x1.FFFFFEp63F},
        {0xFFFF'FF80'0000'0000, 0x1p64F},
        {0xFFFF'FFFF'FFFF'FFFF, 0x1p64F}
    });
    check_values<double, uint64_t>(&conversion_operations::unsigned_to_float, {
        {0x8000'0000'0000'0400, 0x1p63},
        {0x8000'0000'0000'0401, 0x1.0000000000001p63},
        {0x8000'0000'0000'0C00, 0x1.0000000000002p63},
        {0x8000'0000'0000'0BFF, 0x1.0000000000001p63},
        {0xFFFF'FFFF'FFFF'FBFF, 0x1.FFFFFFFFFFFFFp63},
        {0xFFFF'FFFF'FFFF'FC00, 0x1p64},
        {0xFFFF'FFFF'FFFF'FFFF, 0x1p64}
    });
}

TEST(conversion_operations, float_to_signed) {
    check_floats_to_integer<int8_t, int16_t, int32_t, int64_t>(&conversion_operations::float_to_signed);
}

TEST(conversion_operations, float_to_unsigned) {
    check_floats_to_integer<uint8_t, uint16_t, uint32_t, uint64_t>(&conversion_operations::float_to_unsigned);
}

TEST(conversion_operations, float_to_signed_edge_cases) {
    check_values<int8_t, double>(&conversion_operations::float_to_signed, {
        {0.5, 0}, {1.5, 2}, {2.5, 2}, {-0.5, 0}, {-1.5, -2}, {-2.5, -2}, {126.5, 126}, {127.5, 127}, {128, 127}, {-128.5, -128}, {-129, -128}, {1e300, 127}, {-1e300, -128}, {nan_f64, 0}
    });
    check_values<int32_t, double>(&conversion_operations::float_to_signed, {
        {2147483646.5, 2147483646}, {2147483647.5, 2147483647}, {-2147483648.5, std::numeric_limits<int32_t>::min()}, {infinity_f64, 2147483647}, {-infinity_f64, std::numeric_limits<int32_t>::min()}, {nan_f64, 0}
    });
    check_values<int64_t, double>(&conversion_operations::float_to_signed, {
        {0x1p63, std::numeric_limits<int64_t>::max()}, {0x1.FFFFFFFFFFFFFp62, 0x7FFF'FFFF'FFFF'FC00}, {-0x1p63, std::numeric_limits<int64_t>::min()}, {infinity_f64, std::numeric_limits<int64_t>::max()}, {-infinity_f64, std::numeric_limits<int64_t>::min()}, {nan_f64, 0}
    });
    check_values<int64_t, float>(&conversion_operations::float_to_signed, {
        {2.5F, 2}, {-3.5F, -4}, {0x1p63F, std::numeric_limits<int64_t>::max()}, {0x1.FFFFFEp62F, 0x7FFF'FF80'0000'0000}, {-infinity_f32, std::numeric_limits<int64_t>::min()}, {nan_f32, 0}
    });
}

TEST(conversion_operations, float_to_unsigned_edge_cases) {
    check_values<uint8_t, double>(&conversion_operations::float_to_unsigned, {
        {-0.0, 0}, {-0.4, 0}, {-0.5, 0}, {-0.6, 0}, {-1, 0}, {0.5, 0}, {1.5, 2}, {254.5, 254}, {255.5, 255}, {256, 255}, {4294967296.0, 255}, {infinity_f64, 255}, {-infinity_f64, 0}, {nan_f64, 0}
    });
    check_values<uint32_t, double>(&conversion_operations::float_to_unsigned, {
        {-0.5, 0}, {2147483648.5, 2147483648}, {4294967294.5, 4294967294}, {4294967295.5, 4294967295}, {infinity_f64, 4294967295}, {-infinity_f64, 0}, {nan_f64, 0}
    });
    check_values<uint64_t, double>(&conversion_operations::float_to_unsigned, {
        {-0.4, 0}, {-0.5, 0}, {-1, 0}, {2.5, 2}, {4503599627370495.5, 4503599627370496}, {0x1.FFFFFFFFFFFFFp62, 0x7FFF'FFFF'FFFF'FC00}, {0x1p63, 0x8000'0000'0000'0000}, {0x1.0000000000001p63, 0x8000'0000'0000'0800}, {0x1.FFFFFFFFFFFFFp63, 0xFFFF'FFFF'FFFF'F800}, {0x1p64, 0xFFFF'FFFF'FFFF'FFFF}, {infinity_f64, 0xFFFF'FFFF'FFFF'FFFF}, {-infinity_f64, 0}, {nan_f64, 0}
    });
    check_values<uint64_t, float>(&conversion_operations::float_to_unsigned, {
        {-0.5F, 0}, {3.5F, 4}, {0x1p63F, 0x8000'0000'0000'0000}, {0x1.FFFFFEp63F, 0xFFFF'FF00'0000'0000}, {0x1p64F, 0xFFFF'FFFF'FFFF'FFFF}, {-infinity_f32, 0}, {nan_f32, 0}
    });
}

TEST(conversion_operations, float_extend) {
    check_cast<double, float>(&conversion_operations::float_extend, get_floats<float>());
}

TEST(conversion_operations, float_truncate) {
    check_cast<float, double>(&conversion_operations::float_truncate, get_floats<double>());
    check_values<float, double>(&conversion_operations::float_truncate, {
        {0x1.000001p0, 1.0F},
        {0x1.0000010000001p0, 0x1.000002p0F},
        {0x1.000003p0, 0x1.000004p0F},
        {0x1.FFFFFEp127, std::numeric_limits<float>::max()},
        {0x1.FFFFFFp127, infinity_f32},
        {0x1p-149, std::numeric_limits<float>::denorm_min()},
        {0x1p-150, 0.0F},
        {-0x1p-150, -0.0F}
    });
}

TEST(conversion_operations, many_values_at_the_same_time) {
    check_many_values<int64_t, int8_t>(&conversion_operations::extend_signed);
    check_many_values<uint64_t, uint32_t>(&conversion_operations::extend_unsigned);
    check_many_values<uint8_t, uint64_t>(&conversion_operations::truncate);
    check_many_values<float, int16_t>(&conversion_operations::signed_to_float);
    check_many_values<double, uint8_t>(&conversion_operations::unsigned_to_float);
    check_many_values<float, uint64_t>(&conversion_operations::unsigned_to_float);
    check_many_values<int8_t, float>(&conversion_operations::float_to_signed);
    check_many_values<int64_t, double>(&conversion_operations::float_to_signed);
    check_many_values<uint16_t, double>(&conversion_operations::float_to_unsigned);
    check_many_values<uint64_t, float>(&conversion_operations::float_to_unsigned);
    check_many_values<double, float>(&conversion_operations::float_extend);
    check_many_values<float, double>(&conversion_operations::float_truncate);
}
