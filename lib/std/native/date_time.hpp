//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_DATE_TIME_HPP
#define SHADE_DATE_TIME_HPP

#include <cstdint>

/// The structs of `std::time` that the host functions use. See /docs/runtime/standard-library/time.md.
namespace shade {
    /// A moment of a clock that only measures.
    struct instant {
        int64_t nanoseconds = 0;
    };

    /// The time since 1 January 1970 in UTC.
    struct timestamp {
        int64_t nanoseconds = 0;
    };

    struct date_time {
        int32_t year = 0;
        int32_t month = 0;
        int32_t day = 0;
        int32_t hour = 0;
        int32_t minute = 0;
        int32_t second = 0;
        int32_t nanosecond = 0;
        /// The seconds that the clock is ahead of UTC.
        int32_t offset = 0;

        bool operator==(const date_time &) const = default;
    };

    enum class weekday : int32_t { monday, tuesday, wednesday, thursday, friday, saturday, sunday };
} // shade

#endif //SHADE_DATE_TIME_HPP
