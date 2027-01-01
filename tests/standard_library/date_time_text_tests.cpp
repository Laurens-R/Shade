//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <cstdint>
#include <string_view>

#include <gtest/gtest.h>

#include <lib/std/native/date_time_text.hpp>
#include <lib/std/native/error_codes.hpp>

using shade::date_time;
using shade::date_time_text;
namespace errors = shade::error_codes::time;
using namespace std::string_view_literals;

namespace {
    constexpr int32_t hour = 3600;
    constexpr date_time morning = {.year = 2027, .month = 1, .day = 2, .hour = 9, .minute = 30, .second = 5};

    constexpr date_time with_fraction(const int32_t nanosecond) {
        auto date = morning;
        date.nanosecond = nanosecond;

        return date;
    }

    constexpr date_time with_offset(const int32_t offset) {
        auto date = morning;
        date.offset = offset;

        return date;
    }

    void expect_parsed(const std::string_view text, const date_time &date) {
        SCOPED_TRACE(text);
        const auto parsed = date_time_text::parse(text);
        ASSERT_TRUE(parsed) << parsed.error();
        EXPECT_EQ(*parsed, date);
    }

    /// Both directions must give the same.
    void expect_same_text(const date_time &date, const std::string_view text) {
        EXPECT_EQ(date_time_text::get(date), text);
        expect_parsed(text, date);
    }

    void expect_error(const std::string_view text, const uint32_t code) {
        SCOPED_TRACE(text);
        const auto parsed = date_time_text::parse(text);
        ASSERT_FALSE(parsed);
        EXPECT_EQ(parsed.error(), code);
    }
}

TEST(date_time_text, both_directions) {
    expect_same_text(morning, "2027-01-02T09:30:05Z");
    expect_same_text({.year = 1, .month = 1, .day = 1}, "0001-01-01T00:00:00Z");
    expect_same_text({.year = 9999, .month = 12, .day = 31, .hour = 23, .minute = 59, .second = 59, .nanosecond = 999'999'999}, "9999-12-31T23:59:59.999999999Z");
}

TEST(date_time_text, fraction) {
    expect_same_text(with_fraction(500'000'000), "2027-01-02T09:30:05.500Z");
    expect_same_text(with_fraction(1'000'000), "2027-01-02T09:30:05.001Z");
    expect_same_text(with_fraction(1'000), "2027-01-02T09:30:05.000001Z");
    expect_same_text(with_fraction(1), "2027-01-02T09:30:05.000000001Z");
    expect_same_text(with_fraction(123'456'000), "2027-01-02T09:30:05.123456Z");

    expect_parsed("2027-01-02T09:30:05.5Z", with_fraction(500'000'000));
    expect_parsed("2027-01-02T09:30:05.12Z", with_fraction(120'000'000));
    expect_parsed("2027-01-02T09:30:05.1234Z", with_fraction(123'400'000));
    expect_parsed("2027-01-02T09:30:05.00000000Z", morning);
}

TEST(date_time_text, offset) {
    expect_same_text(with_offset(hour), "2027-01-02T09:30:05+01:00");
    expect_same_text(with_offset(-(3 * hour + 1800)), "2027-01-02T09:30:05-03:30");
    expect_same_text(with_offset(23 * hour + 59 * 60), "2027-01-02T09:30:05+23:59");
    expect_same_text(with_offset(-(23 * hour + 59 * 60)), "2027-01-02T09:30:05-23:59");
    expect_same_text(with_offset(-60), "2027-01-02T09:30:05-00:01");
    expect_parsed("2027-01-02T09:30:05+00:00", morning);
    expect_parsed("2027-01-02T09:30:05-00:00", morning);

    //only whole minutes, rounded down
    EXPECT_EQ(date_time_text::get(with_offset(19 * 60 + 32)), "2027-01-02T09:30:05+00:19");
    EXPECT_EQ(date_time_text::get(with_offset(-(19 * 60 + 32))), "2027-01-02T09:30:05-00:20");
    EXPECT_EQ(date_time_text::get(with_offset(59)), "2027-01-02T09:30:05Z");
}

TEST(date_time_text, space) {
    expect_parsed("2027-01-02 09:30:05Z", morning);
}

TEST(date_time_text, other_forms) {
    for (const auto text : {
        ""sv,
        "2027"sv,
        "2027-01-02"sv,
        "2027-01-02T09:30Z"sv,
        "2027-01-02T09:30:05"sv,
        " 2027-01-02T09:30:05Z"sv,
        "2027-01-02T09:30:05Z "sv,
        "2027-01-02T09:30:05ZZ"sv,
        "2027-01-02t09:30:05Z"sv,
        "2027-01-02T09:30:05z"sv,
        "2027-01-02  09:30:05Z"sv,
        "20270102T093005Z"sv,
        "2027/01/02T09:30:05Z"sv,
        "2027-1-2T09:30:05Z"sv,
        "02027-01-02T09:30:05Z"sv,
        "+027-01-02T09:30:05Z"sv,
        "-027-01-02T09:30:05Z"sv,
        "2027-+1-02T09:30:05Z"sv,
        "2027--1-02T09:30:05Z"sv,
        "2027-01-02T09:30:05.Z"sv,
        "2027-01-02T09:30:05,5Z"sv,
        "2027-01-02T09:30:05.1234567890Z"sv,
        "2027-01-02T09:30:05.-5Z"sv,
        "2027-01-02T09:30:05.5"sv,
        "2027-01-02T09:30:05+01"sv,
        "2027-01-02T09:30:05+0100"sv,
        "2027-01-02T09:30:05+01:0"sv,
        "2027-01-02T09:30:05+01:000"sv,
        "2027-01-02T09:30:05*01:00"sv,
        "2027-01-02T09:30:05Z\0"sv,
        "\xD9\xA2" "027-01-02T09:30:05Z"sv
    }) {
        expect_error(text, errors::invalid_text);
    }
}

TEST(date_time_text, dates_that_do_not_exist) {
    for (const auto text : {
        "0000-01-01T00:00:00Z"sv,
        "2027-02-29T00:00:00Z"sv,
        "2027-13-01T00:00:00Z"sv,
        "2027-00-01T00:00:00Z"sv,
        "2027-01-02T24:00:00Z"sv,
        "2027-01-02T09:60:00Z"sv,
        "2027-01-02T23:59:60Z"sv,
        "2027-01-02T09:30:05+24:00"sv,
        "2027-01-02T09:30:05+01:60"sv
    }) {
        expect_error(text, errors::invalid_date);
    }
}
