//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <span>
#include <string_view>

#include <gtest/gtest.h>

#include <shared/limits.hpp>
#include <shared/utils/number_text.hpp>

using shade::number_text;

TEST(number_text, integers) {
    EXPECT_EQ(number_text::get(int8_t{-128}), "-128");
    EXPECT_EQ(number_text::get(uint8_t{65}), "65");
    EXPECT_EQ(number_text::get(std::numeric_limits<int64_t>::min()), "-9223372036854775808");
    EXPECT_EQ(number_text::get(std::numeric_limits<uint64_t>::max()), "18446744073709551615");
}

TEST(number_text, booleans) {
    EXPECT_EQ(number_text::get(true), "true");
    EXPECT_EQ(number_text::get(false), "false");
}

TEST(number_text, floating_point) {
    EXPECT_EQ(number_text::get(2.0), "2.0");
    EXPECT_EQ(number_text::get(-0.0), "-0.0");
    EXPECT_EQ(number_text::get(0.1), "0.1");
    EXPECT_EQ(number_text::get(0.1F), "0.1");
    EXPECT_EQ(number_text::get(1e300), "1e+300");
}

TEST(number_text, special_values) {
    constexpr auto infinity = std::numeric_limits<double>::infinity();
    EXPECT_EQ(number_text::get(infinity), "inf");
    EXPECT_EQ(number_text::get(-infinity), "-inf");
    EXPECT_EQ(number_text::get(std::numeric_limits<double>::quiet_NaN()), "nan");
    EXPECT_EQ(number_text::get(-std::numeric_limits<float>::quiet_NaN()), "nan");
}

TEST(number_text, longest_numbers) {
    EXPECT_EQ(number_text::get(std::numeric_limits<double>::lowest()), "-1.7976931348623157e+308");
    EXPECT_EQ(number_text::get(-std::numeric_limits<double>::min()), "-2.2250738585072014e-308");
    EXPECT_EQ(number_text::get(std::numeric_limits<double>::denorm_min()), "5e-324");
    EXPECT_EQ(number_text::get(std::numeric_limits<float>::max()), "3.4028235e+38");
    EXPECT_EQ(number_text::get(std::numeric_limits<float>::denorm_min()), "1e-45");
    //the longest ones without an exponent
    EXPECT_EQ(number_text::get(-0.00012345678901234567), "-0.00012345678901234567");
    EXPECT_EQ(number_text::get(-1234567890123456.8), "-1234567890123456.8");
}

//see /docs/language/types/primitive-types.md#strings
TEST(number_text, form_with_or_without_an_exponent) {
    EXPECT_EQ(number_text::get(0.0), "0.0");
    EXPECT_EQ(number_text::get(10000.0), "10000.0");
    EXPECT_EQ(number_text::get(100000.0), "100000.0");
    EXPECT_EQ(number_text::get(-123456.5), "-123456.5");
    EXPECT_EQ(number_text::get(1e15), "1000000000000000.0");
    EXPECT_EQ(number_text::get(9999999999999998.0), "9999999999999998.0");
    EXPECT_EQ(number_text::get(1e16), "1e+16");
    EXPECT_EQ(number_text::get(-1.5e16), "-1.5e+16");
    EXPECT_EQ(number_text::get(1e16F), "1e+16");
    EXPECT_EQ(number_text::get(1e22), "1e+22");

    EXPECT_EQ(number_text::get(0.001), "0.001");
    EXPECT_EQ(number_text::get(0.0001), "0.0001");
    EXPECT_EQ(number_text::get(0.0001F), "0.0001");
    EXPECT_EQ(number_text::get(0.00009999), "9.999e-05");
    EXPECT_EQ(number_text::get(-0.00001), "-1e-05");
}

//zeros are added after the last digit that is needed, and not the digits of the stored value
TEST(number_text, fewest_digits_of_a_large_number) {
    EXPECT_EQ(number_text::get(123456789.0F), "123456790.0");
    EXPECT_EQ(number_text::get(123456789.0), "123456789.0");
    EXPECT_EQ(number_text::get(10342877184.0F), "10342877000.0");
    EXPECT_EQ(number_text::get(10342877184.0), "10342877184.0");
    EXPECT_EQ(number_text::get(16777216.0F), "16777216.0");
    EXPECT_EQ(number_text::get(1234567890123456774144.0), "1.2345678901234568e+21");
}

//every text gives the same value when read back
TEST(number_text, reading_back) {
    uint64_t bits = 1;

    for (int32_t count = 0; count < 200'000; ++count) {
        //a simple generator, so that every run has the same numbers
        bits = bits * 6364136223846793005 + 1442695040888963407;
        const auto number = std::bit_cast<double>(bits);
        const auto small_number = std::bit_cast<float>(static_cast<uint32_t>(bits >> 32));
        //most random bits give an exponent, so these are in the range without one
        const auto full_number = static_cast<double>(static_cast<int64_t>(bits)) / 1e7;

        if (std::isfinite(number)) {
            ASSERT_EQ(std::strtod(number_text::get(number).c_str(), nullptr), number);
        }

        if (std::isfinite(small_number)) {
            ASSERT_EQ(std::strtof(number_text::get(small_number).c_str(), nullptr), small_number);
        }

        ASSERT_EQ(std::strtod(number_text::get(full_number).c_str(), nullptr), full_number);
    }
}

TEST(number_text, write_only_writes_the_text) {
    std::array<char, shade::limits::loose_text_size + 1> memory;
    memory.fill('#');
    const auto length = number_text::write(std::span(memory).first<shade::limits::loose_text_size>(), 2.0);

    EXPECT_EQ(length, 3);
    EXPECT_EQ(std::string_view(memory.data(), 5), "2.0##");
    EXPECT_EQ(memory.back(), '#');
}
