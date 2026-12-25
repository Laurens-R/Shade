//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <array>
#include <cstdint>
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
    //the longest one without an exponent
    EXPECT_EQ(number_text::get(-1234567890123456774144.0), "-1234567890123456774144.0");
}

TEST(number_text, form_with_or_without_an_exponent) {
    //whichever is shorter
    EXPECT_EQ(number_text::get(10000.0), "10000.0");
    EXPECT_EQ(number_text::get(100000.0), "1e+05");
    EXPECT_EQ(number_text::get(123456.0), "123456.0");
    EXPECT_EQ(number_text::get(0.001), "0.001");
    EXPECT_EQ(number_text::get(0.0001), "1e-04");
}

TEST(number_text, write_only_writes_the_text) {
    std::array<char, shade::limits::loose_text_size + 1> memory;
    memory.fill('#');
    const auto length = number_text::write(std::span(memory).first<shade::limits::loose_text_size>(), 2.0);

    EXPECT_EQ(length, 3);
    EXPECT_EQ(std::string_view(memory.data(), 5), "2.0##");
    EXPECT_EQ(memory.back(), '#');
}
