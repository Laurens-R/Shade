//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <lib/std/native/error_codes.hpp>
#include <lib/std/native/local_time.hpp>

#include "standard_program.hpp"

namespace {
    constexpr std::string_view import = "import \"$lib/std/time.shade\";\n";

    void expect_time_run(const std::string_view statements, const std::string_view description) {
        expect_standard_run(std::string(import) + std::string(statements), description);
    }

    /// Each condition must hold.
    void expect_all(const std::string_view declarations, const std::vector<std::string_view> &conditions) {
        expect_time_run(add_conditions(declarations, conditions), all_conditions_hold);
    }

#ifdef PLATFORM_MACOS
    /// Gives the process another time zone until the end of the scope.
    class changed_zone {
        private:
            std::optional<std::string> p_previous;

        public:
            explicit changed_zone(const char *const name) {
                if (const auto *const previous = std::getenv("TZ")) {
                    p_previous = previous;
                }

                setenv("TZ", name, 1);
                tzset();
            }

            ~changed_zone() {
                if (p_previous) {
                    setenv("TZ", p_previous->c_str(), 1);
                } else {
                    unsetenv("TZ");
                }

                tzset();
            }

            changed_zone(const changed_zone &) = delete;
            changed_zone &operator=(const changed_zone &) = delete;
    };
#endif
}

TEST(standard_time, durations) {
    expect_all("", {
        "std::time::nanoseconds(5).nanoseconds == 5",
        "std::time::microseconds(5).nanoseconds == 5000",
        "std::time::milliseconds(-5).nanoseconds == -5000000",
        "std::time::seconds(5).nanoseconds == 5000000000",
        "std::time::minutes(5).nanoseconds == 300000000000",
        "std::time::hours(5).nanoseconds == 18000000000000",
        "std::time::nanoseconds(1500).in_microseconds() == 1.5",
        "std::time::microseconds(1500).in_milliseconds() == 1.5",
        "std::time::milliseconds(-1500).in_seconds() == -1.5",
        "std::time::seconds(90).in_minutes() == 1.5",
        "std::time::minutes(90).in_hours() == 1.5"
    });
}

TEST(standard_time, calculating) {
    expect_all(R"(
std::time::duration short = std::time::seconds(2);
std::time::duration long = std::time::seconds(5);
std::time::timestamp early = { nanoseconds = 100 };
std::time::timestamp late = { nanoseconds = 300 };
std::time::instant first = { nanoseconds = 10 };
std::time::instant second = { nanoseconds = 30 };
)", {
        "std::time::add(short, long).nanoseconds == 7000000000",
        "std::time::subtract(short, long).nanoseconds == -3000000000",
        "std::time::add(early, std::time::nanoseconds(5)).nanoseconds == 105",
        "std::time::subtract(early, std::time::nanoseconds(105)).nanoseconds == -5",
        "std::time::subtract(late, early).nanoseconds == 200",
        "std::time::subtract(first, second).nanoseconds == -20",
        "std::time::compare(short, long) < 0 && std::time::compare(long, short) > 0 && std::time::compare(short, short) == 0",
        "std::time::compare(early, late) < 0 && std::time::compare(late, early) > 0 && std::time::compare(late, late) == 0",
        "std::time::compare(first, second) < 0 && std::time::compare(second, first) > 0 && std::time::compare(first, first) == 0"
    });
}

TEST(standard_time, comparing_the_largest_numbers) {
    //a comparison by subtracting would overflow
    expect_all(R"(
std::time::timestamp first = { nanoseconds = -9223372036854775808 };
std::time::timestamp last = { nanoseconds = 9223372036854775807 };
)", {
        "std::time::compare(first, last) < 0",
        "std::time::compare(last, first) > 0"
    });
}

TEST(standard_time, clocks) {
    const auto before = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    expect_all("i64 before = " + std::to_string(before) + ";" + R"(
std::time::timestamp now = std::time::get_timestamp();
std::time::timestamp earlier = { nanoseconds = before };
std::time::instant start = std::time::get_instant();
bool goes_back = false;

for (i32 i = 0; i < 1000; ++i) {
    if (std::time::elapsed(start).nanoseconds < 0) { goes_back = true; }
}

// waits for the clock, which has steps
while (std::time::elapsed(start).nanoseconds == 0) { }
)", {
        "!goes_back",
        "now.nanoseconds >= before",
        "std::time::subtract(now, earlier).in_hours() < 1.0"
    });
}

TEST(standard_time, dates) {
    expect_all(R"(
std::time::date_time date = std::time::to_utc({ nanoseconds = 1798795800123456789 });
std::time::date_time midnight = { year = 2027, month = 2, day = 28 };
)", {
        "date.year == 2027 && date.month == 1 && date.day == 1",
        "date.hour == 9 && date.minute == 30 && date.second == 0 && date.nanosecond == 123456789 && date.offset == 0",
        "std::time::to_timestamp(date).is_ok()",
        "std::time::to_timestamp(date).value.nanoseconds == 1798795800123456789",
        "std::time::get_weekday(date) == std::time::weekday::friday",
        "std::time::get_weekday(midnight) == std::time::weekday::sunday",
        "std::time::to_text(date) == \"2027-01-01T09:30:00.123456789Z\"",
        "std::time::to_text(midnight) == \"2027-02-28T00:00:00Z\"",
        "std::time::to_text(std::time::parse(\"2027-01-01 09:30:00+01:00\").value) == \"2027-01-01T09:30:00+01:00\"",
        "std::time::parse(\"2027-01-01T09:30:00.5-02:00\").value.nanosecond == 500000000"
    });
}

TEST(standard_time, errors) {
    expect_all(R"(
std::result<std::time::timestamp> no_date = std::time::to_timestamp({ year = 2027, month = 2, day = 30 });
std::result<std::time::timestamp> too_late = std::time::to_timestamp({ year = 2263, month = 1, day = 1 });
std::result<std::time::date_time> no_text = std::time::parse("tomorrow");
std::result<std::time::date_time> no_parsed_date = std::time::parse("2027-02-30T00:00:00Z");
std::result<std::time::date_time> no_local_date = std::time::with_local_offset({ year = 2027, month = 2, day = 30 });
)", {
        "no_date.error_code == std::time::errors::invalid_date && no_date.value.nanoseconds == 0",
        "no_date.error_text == \"The date or time does not exist.\"",
        "too_late.error_code == std::time::errors::out_of_range",
        "too_late.error_text == \"The date does not fit in a timestamp, which goes from the year 1677 to 2262.\"",
        "no_text.error_code == std::time::errors::invalid_text && no_text.value.year == 0",
        "no_text.error_text == \"The text is not a date and time such as `2027-01-01T09:30:00Z`.\"",
        "no_parsed_date.error_code == std::time::errors::invalid_date",
        "no_local_date.error_code == std::time::errors::invalid_date"
    });
}

TEST(standard_time, mistakes) {
    expect_time_run("std::time::date_time date = { year = 2027, month = 2, day = 30 };\n\nstd::time::to_text(date);", "runtime error: main.shade:4: The date or time does not exist.");
    expect_time_run("std::time::date_time date;\nstd::time::get_weekday(date);", "runtime error: main.shade:3: The date or time does not exist.");
}

TEST(standard_time, error_codes) {
    const auto expect_code = [](const std::string &name, const uint32_t code) {
        expect_time_run("exit i32(std::time::errors::" + name + ");", "exit code " + std::to_string(code));
    };

    expect_code("invalid_date", shade::error_codes::time::invalid_date);
    expect_code("invalid_text", shade::error_codes::time::invalid_text);
    expect_code("out_of_range", shade::error_codes::time::out_of_range);
    expect_code("skipped_time", shade::error_codes::time::skipped_time);
}

TEST(standard_time, local_time_of_this_computer) {
    //in whatever zone this is
    expect_all(R"(
std::time::timestamp now = std::time::get_timestamp();
std::time::date_time local = std::time::to_local(now);
std::result<std::time::date_time> noon = std::time::with_local_offset({ year = 2027, month = 1, day = 15, hour = 12 });
)", {
        "std::time::to_timestamp(local).value.nanoseconds == now.nanoseconds",
        "noon.is_ok()",
        "std::time::to_local(std::time::to_timestamp(noon.value).value).hour == 12"
    });
}

TEST(standard_time, local_time_of_all_moments) {
    //the first and last moment of a timestamp, and the first and last year of a date
    for (const int64_t seconds : {INT64_C(-62135596800), INT64_C(-9223372037), INT64_C(-1), INT64_C(0), INT64_C(9223372036), INT64_C(253402300799)}) {
        const auto offset = shade::local_time::get_offset(seconds);
        EXPECT_LT(offset, 24 * 3600) << seconds;
        EXPECT_GT(offset, -24 * 3600) << seconds;
    }
}

#ifdef PLATFORM_MACOS
TEST(standard_time, zone_with_a_clock_that_changes) {
    const changed_zone zone("Europe/Amsterdam");
    expect_all(R"(
std::time::date_time winter = std::time::to_local({ nanoseconds = 1798795800000000000 });
std::time::date_time summer = std::time::to_local({ nanoseconds = 1814400000000000000 });
std::result<std::time::date_time> skipped = std::time::with_local_offset({ year = 2027, month = 3, day = 28, hour = 2, minute = 30 });
std::result<std::time::date_time> twice = std::time::with_local_offset({ year = 2027, month = 10, day = 31, hour = 2, minute = 30 });
)", {
        "std::time::to_text(winter) == \"2027-01-01T10:30:00+01:00\"",
        "std::time::to_text(summer) == \"2027-07-01T02:00:00+02:00\"",
        "skipped.error_code == std::time::errors::skipped_time",
        "skipped.error_text == \"The local clock skips this time.\"",
        "std::time::to_text(twice.value) == \"2027-10-31T02:30:00+02:00\""
    });
}

TEST(standard_time, zone_behind_utc) {
    const changed_zone zone("America/New_York");
    expect_all("std::time::date_time date = std::time::to_local({ nanoseconds = 0 });", {"std::time::to_text(date) == \"1969-12-31T19:00:00-05:00\""});
}
#endif

#ifdef PLATFORM_WINDOWS
TEST(standard_time, zones_of_windows) {
    constexpr int32_t hour = 3600;
    constexpr std::wstring_view amsterdam = L"W. Europe Standard Time";
    //the clock changes on 28 March and 31 October 2027, at 1:00 in UTC
    EXPECT_EQ(shade::local_time::get_offset(1806195599, amsterdam), hour);
    EXPECT_EQ(shade::local_time::get_offset(1806195600, amsterdam), 2 * hour);
    EXPECT_EQ(shade::local_time::get_offset(1824944399, amsterdam), 2 * hour);
    EXPECT_EQ(shade::local_time::get_offset(1824944400, amsterdam), hour);
    EXPECT_EQ(shade::local_time::get_offset(0, L"Eastern Standard Time"), -5 * hour);
}
#endif
