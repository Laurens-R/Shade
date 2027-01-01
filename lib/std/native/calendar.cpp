//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "calendar.hpp"

#include <algorithm>
#include <chrono>
#include <compare>
#include <limits>
#include <optional>

#include "error_codes.hpp"

namespace shade {
    namespace {
        constexpr int64_t nanoseconds_per_second = 1'000'000'000;
        constexpr int32_t seconds_per_minute = 60;
        constexpr int32_t seconds_per_hour = 60 * seconds_per_minute;
        constexpr int32_t seconds_per_day = 24 * seconds_per_hour;
        constexpr int32_t first_year = 1;
        constexpr int32_t last_year = 9999;

        /// A timestamp in two parts, which also has room for the moments that do not fit in one.
        struct split_moment {
            int64_t seconds;
            /// Never negative.
            int64_t nanosecond;

            auto operator<=>(const split_moment &) const = default;
        };

        constexpr split_moment split(const timestamp moment) {
            const auto seconds = moment.nanoseconds / nanoseconds_per_second;
            const auto nanosecond = moment.nanoseconds % nanoseconds_per_second;

            //C++ rounds to zero, and a moment before 1970 must be rounded down
            return nanosecond < 0 ? split_moment{seconds - 1, nanosecond + nanoseconds_per_second} : split_moment{seconds, nanosecond};
        }

        constexpr bool is_between(const int32_t value, const int32_t first, const int32_t last) {
            return value >= first && value <= last;
        }

        std::chrono::year_month_day get_day(const date_time &date) {
            return {std::chrono::year(date.year), std::chrono::month(static_cast<uint32_t>(date.month)), std::chrono::day(static_cast<uint32_t>(date.day))};
        }

        /// The seconds since 1970 on the clock of the date itself, so without its offset.
        int64_t get_clock_seconds(const date_time &date) {
            const int64_t days = std::chrono::sys_days(get_day(date)).time_since_epoch().count();

            return days * seconds_per_day + date.hour * seconds_per_hour + date.minute * seconds_per_minute + date.second;
        }
    }

    bool calendar::is_valid(const date_time &date) {
        //`<chrono>` only keeps the lowest bits of these numbers, so they are compared first
        return is_between(date.year, first_year, last_year)
            && is_between(date.month, 1, 12)
            && is_between(date.day, 1, 31)
            && get_day(date).ok()
            && is_between(date.hour, 0, 23)
            && is_between(date.minute, 0, 59)
            && is_between(date.second, 0, 59)
            && is_between(date.nanosecond, 0, nanoseconds_per_second - 1)
            && is_between(date.offset, 1 - seconds_per_day, seconds_per_day - 1);
    }

    date_time calendar::to_date_time(const timestamp moment, const int32_t offset) {
        const auto [seconds, nanosecond] = split(moment);
        const std::chrono::sys_seconds clock(std::chrono::seconds(seconds + offset));
        const auto midnight = std::chrono::floor<std::chrono::days>(clock);
        const std::chrono::year_month_day day(midnight);
        const std::chrono::hh_mm_ss time(clock - midnight);

        return {
            .year = static_cast<int32_t>(day.year()),
            .month = static_cast<int32_t>(static_cast<uint32_t>(day.month())),
            .day = static_cast<int32_t>(static_cast<uint32_t>(day.day())),
            .hour = static_cast<int32_t>(time.hours().count()),
            .minute = static_cast<int32_t>(time.minutes().count()),
            .second = static_cast<int32_t>(time.seconds().count()),
            .nanosecond = static_cast<int32_t>(nanosecond),
            .offset = offset
        };
    }

    std::expected<timestamp, uint32_t> calendar::to_timestamp(const date_time &date) {
        constexpr auto first = split({std::numeric_limits<int64_t>::min()});
        constexpr auto last = split({std::numeric_limits<int64_t>::max()});

        if (!is_valid(date)) {
            return std::unexpected(error_codes::time::invalid_date);
        }

        auto [seconds, nanosecond] = split_moment{get_clock_seconds(date) - date.offset, date.nanosecond};

        if (const split_moment moment = {seconds, nanosecond}; moment < first || moment > last) {
            return std::unexpected(error_codes::time::out_of_range);
        }

        //the whole seconds of the first moment do not fit on their own, so both parts get the same sign
        if (seconds < 0) {
            seconds++;
            nanosecond -= nanoseconds_per_second;
        }

        return timestamp{seconds * nanoseconds_per_second + nanosecond};
    }

    std::expected<date_time, uint32_t> calendar::with_local_offset(date_time date, const offset_function get_offset) {
        date.offset = 0;

        if (!is_valid(date)) {
            return std::unexpected(error_codes::time::invalid_date);
        }

        const auto seconds = get_clock_seconds(date);
        std::optional<int32_t> offset;

        //the clock does not change twice in two days, so one of these is correct if the time exists
        for (const auto possible : {get_offset(seconds - seconds_per_day), get_offset(seconds + seconds_per_day)}) {
            if (get_offset(seconds - possible) == possible) {
                //the largest offset is the earliest moment
                offset = std::max(possible, offset.value_or(possible));
            }
        }

        if (!offset) {
            return std::unexpected(error_codes::time::skipped_time);
        }

        date.offset = *offset;

        return date;
    }

    weekday calendar::get_weekday(const date_time &date) {
        const std::chrono::weekday day{std::chrono::sys_days(get_day(date))};

        //this counts from 1 for monday
        return static_cast<weekday>(day.iso_encoding() - 1);
    }

    int64_t calendar::get_seconds(const timestamp moment) {
        return split(moment).seconds;
    }
} // shade
