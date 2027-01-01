//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <cstdint>
#include <limits>

#include <gtest/gtest.h>

#include <lib/std/native/calendar.hpp>
#include <lib/std/native/error_codes.hpp>

using shade::calendar;
using shade::date_time;
using shade::timestamp;
using shade::weekday;
namespace errors = shade::error_codes::time;

namespace {
    constexpr int64_t second = 1'000'000'000;
    constexpr int32_t hour = 3600;
    constexpr int64_t day = 24 * hour;

    /// Both directions must give the same.
    void expect_same_moment(const date_time &date, const int64_t nanoseconds) {
        SCOPED_TRACE(nanoseconds);
        EXPECT_EQ(calendar::to_date_time({nanoseconds}, date.offset), date);
        const auto moment = calendar::to_timestamp(date);
        ASSERT_TRUE(moment) << moment.error();
        EXPECT_EQ(moment->nanoseconds, nanoseconds);
    }

    void expect_error(const date_time &date, const uint32_t code) {
        const auto moment = calendar::to_timestamp(date);
        ASSERT_FALSE(moment) << date.year << "-" << date.month << "-" << date.day;
        EXPECT_EQ(moment.error(), code);
    }

    /// A zone that is one hour ahead of UTC, and two hours from 28 March 2027 until 31 October 2027, both at 1:00 in UTC.
    int32_t get_offset(const int64_t seconds) {
        return seconds >= 1806195600 && seconds < 1824944400 ? 2 * hour : hour;
    }
}

TEST(calendar, both_directions) {
    expect_same_moment({.year = 1970, .month = 1, .day = 1}, 0);
    expect_same_moment({.year = 1970, .month = 1, .day = 1, .nanosecond = 1}, 1);
    expect_same_moment({.year = 1969, .month = 12, .day = 31, .hour = 23, .minute = 59, .second = 59, .nanosecond = 999'999'999}, -1);
    expect_same_moment({.year = 1969, .month = 12, .day = 31, .hour = 23, .minute = 59, .second = 59}, -second);
    expect_same_moment({.year = 2000, .month = 2, .day = 29, .hour = 12}, 951'825'600 * second);
    expect_same_moment({.year = 2027, .month = 1, .day = 1, .hour = 9, .minute = 30, .nanosecond = 123'456'789}, 1'798'795'800 * second + 123'456'789);
}

TEST(calendar, offset) {
    expect_same_moment({.year = 1970, .month = 1, .day = 1, .hour = 1, .offset = hour}, 0);
    expect_same_moment({.year = 1969, .month = 12, .day = 31, .hour = 19, .offset = -5 * hour}, 0);
    expect_same_moment({.year = 1970, .month = 1, .day = 1, .hour = 0, .minute = 19, .second = 32, .offset = 19 * 60 + 32}, 0);
}

TEST(calendar, first_and_last_moment) {
    constexpr auto first = std::numeric_limits<int64_t>::min();
    constexpr auto last = std::numeric_limits<int64_t>::max();
    constexpr date_time first_date = {.year = 1677, .month = 9, .day = 21, .hour = 0, .minute = 12, .second = 43, .nanosecond = 145'224'192};
    constexpr date_time last_date = {.year = 2262, .month = 4, .day = 11, .hour = 23, .minute = 47, .second = 16, .nanosecond = 854'775'807};
    expect_same_moment(first_date, first);
    expect_same_moment(last_date, last);

    auto before = first_date;
    before.nanosecond--;
    expect_error(before, errors::out_of_range);
    auto after = last_date;
    after.nanosecond++;
    expect_error(after, errors::out_of_range);
    //the offset counts as well
    after = last_date;
    after.offset = -1;
    expect_error(after, errors::out_of_range);
    expect_error({.year = 1, .month = 1, .day = 1}, errors::out_of_range);
    expect_error({.year = 9999, .month = 12, .day = 31}, errors::out_of_range);
}

TEST(calendar, dates_that_do_not_exist) {
    EXPECT_TRUE(calendar::is_valid({.year = 1, .month = 1, .day = 1}));
    EXPECT_TRUE(calendar::is_valid({.year = 9999, .month = 12, .day = 31, .hour = 23, .minute = 59, .second = 59, .nanosecond = 999'999'999, .offset = -24 * hour + 1}));
    EXPECT_TRUE(calendar::is_valid({.year = 2000, .month = 2, .day = 29}));
    EXPECT_TRUE(calendar::is_valid({.year = 2024, .month = 2, .day = 29}));

    for (const auto &date : {
        date_time{.year = 0, .month = 1, .day = 1},
        date_time{.year = -1, .month = 1, .day = 1},
        date_time{.year = 10000, .month = 1, .day = 1},
        //these are the same as another year if only 16 bits are used
        date_time{.year = 65536 + 2000, .month = 1, .day = 1},
        date_time{.year = 2000, .month = 0, .day = 1},
        date_time{.year = 2000, .month = 13, .day = 1},
        date_time{.year = 2000, .month = 257, .day = 1},
        date_time{.year = 2000, .month = -1, .day = 1},
        date_time{.year = 2000, .month = 1, .day = 0},
        date_time{.year = 2000, .month = 1, .day = 32},
        date_time{.year = 2000, .month = 1, .day = 257},
        date_time{.year = 2000, .month = 4, .day = 31},
        date_time{.year = 2000, .month = 2, .day = 30},
        date_time{.year = 1900, .month = 2, .day = 29},
        date_time{.year = 2027, .month = 2, .day = 29},
        date_time{.year = 2000, .month = 1, .day = 1, .hour = 24},
        date_time{.year = 2000, .month = 1, .day = 1, .hour = -1},
        date_time{.year = 2000, .month = 1, .day = 1, .minute = 60},
        date_time{.year = 2000, .month = 1, .day = 1, .minute = -1},
        date_time{.year = 2000, .month = 1, .day = 1, .second = 60},
        date_time{.year = 2000, .month = 1, .day = 1, .second = -1},
        date_time{.year = 2000, .month = 1, .day = 1, .nanosecond = 1'000'000'000},
        date_time{.year = 2000, .month = 1, .day = 1, .nanosecond = -1},
        date_time{.year = 2000, .month = 1, .day = 1, .offset = 24 * hour},
        date_time{.year = 2000, .month = 1, .day = 1, .offset = -24 * hour},
        date_time{}
    }) {
        EXPECT_FALSE(calendar::is_valid(date));
        expect_error(date, errors::invalid_date);
        const auto local = calendar::with_local_offset(date, get_offset);

        //the offset is replaced, so it does not have to be correct
        if (date.offset == 0) {
            ASSERT_FALSE(local);
            EXPECT_EQ(local.error(), errors::invalid_date);
        } else {
            EXPECT_TRUE(local);
        }
    }
}

TEST(calendar, weekday) {
    EXPECT_EQ(calendar::get_weekday({.year = 1970, .month = 1, .day = 1}), weekday::thursday);
    EXPECT_EQ(calendar::get_weekday({.year = 2027, .month = 1, .day = 1}), weekday::friday);
    EXPECT_EQ(calendar::get_weekday({.year = 2027, .month = 1, .day = 3}), weekday::sunday);
    EXPECT_EQ(calendar::get_weekday({.year = 2027, .month = 1, .day = 4}), weekday::monday);
    EXPECT_EQ(calendar::get_weekday({.year = 1, .month = 1, .day = 1}), weekday::monday);
    EXPECT_EQ(calendar::get_weekday({.year = 9999, .month = 12, .day = 31}), weekday::friday);
}

TEST(calendar, local_offset) {
    const auto expect_offset = [](date_time date, const int32_t offset) {
        const auto local = calendar::with_local_offset(date, get_offset);
        ASSERT_TRUE(local) << local.error();
        date.offset = offset;
        EXPECT_EQ(*local, date);
    };

    expect_offset({.year = 2027, .month = 1, .day = 1, .hour = 9, .nanosecond = 5}, hour);
    expect_offset({.year = 2027, .month = 7, .day = 1, .hour = 9}, 2 * hour);
    //an offset that was given is replaced
    expect_offset({.year = 2027, .month = 7, .day = 1, .hour = 9, .offset = -5 * hour}, 2 * hour);
    //also for a date that does not fit in a timestamp
    expect_offset({.year = 9999, .month = 12, .day = 31}, hour);
}

TEST(calendar, clock_that_goes_forward) {
    const auto find = [](const int32_t at_hour, const int32_t minute, const int32_t second) {
        return calendar::with_local_offset({.year = 2027, .month = 3, .day = 28, .hour = at_hour, .minute = minute, .second = second}, get_offset);
    };

    EXPECT_EQ(find(1, 59, 59)->offset, hour);
    ASSERT_FALSE(find(2, 0, 0));
    EXPECT_EQ(find(2, 0, 0).error(), errors::skipped_time);
    EXPECT_EQ(find(2, 59, 59).error(), errors::skipped_time);
    EXPECT_EQ(find(3, 0, 0)->offset, 2 * hour);
}

TEST(calendar, clock_that_goes_back) {
    const auto find = [](const int32_t at_hour, const int32_t minute, const int32_t second) {
        return calendar::with_local_offset({.year = 2027, .month = 10, .day = 31, .hour = at_hour, .minute = minute, .second = second}, get_offset);
    };

    EXPECT_EQ(find(1, 59, 59)->offset, 2 * hour);
    //these occur twice, and the first one is still in summer time
    EXPECT_EQ(find(2, 0, 0)->offset, 2 * hour);
    EXPECT_EQ(find(2, 59, 59)->offset, 2 * hour);
    EXPECT_EQ(find(3, 0, 0)->offset, hour);
}

TEST(calendar, day_that_is_skipped) {
    //as Samoa did on 30 December 2011, when it moved to the other side of the date line
    constexpr int64_t change = 1'325'239'200;
    const auto get_samoa_offset = [](const int64_t seconds) { return seconds < change ? -10 * hour : 14 * hour; };
    EXPECT_EQ(calendar::with_local_offset({.year = 2011, .month = 12, .day = 29, .hour = 23}, get_samoa_offset)->offset, -10 * hour);
    EXPECT_EQ(calendar::with_local_offset({.year = 2011, .month = 12, .day = 30, .hour = 12}, get_samoa_offset).error(), errors::skipped_time);
    EXPECT_EQ(calendar::with_local_offset({.year = 2011, .month = 12, .day = 31}, get_samoa_offset)->offset, 14 * hour);
}

TEST(calendar, every_day_follows_the_previous_one) {
    //from 1 January 1700 to after 2200
    for (int64_t number = -98'615; number < 90'000; ++number) {
        const auto date = calendar::to_date_time({number * day * second}, 0);
        ASSERT_TRUE(calendar::is_valid(date));
        ASSERT_EQ(calendar::to_timestamp(date)->nanoseconds, number * day * second);
        //1 January 1970 is a thursday
        ASSERT_EQ(static_cast<int64_t>(calendar::get_weekday(date)), ((number + 3) % 7 + 7) % 7);
    }
}
