//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstdint>
#include <limits>

#include <gtest/gtest.h>

#include <runtime/number_text.hpp>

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
