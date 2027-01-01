//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_CALENDAR_HPP
#define SHADE_CALENDAR_HPP

#include <cstdint>
#include <expected>

#include "date_time.hpp"

namespace shade {
    /// Calculates with dates. A failure is one of the codes in `error_codes::time`. See /docs/runtime/standard-library/time.md#dates.
    class calendar {
        public:
            /// Gives the offset of a clock, in seconds, at a number of seconds since 1970 in UTC.
            using offset_function = int32_t (*)(int64_t seconds);

            [[nodiscard]] static bool is_valid(const date_time &date);
            [[nodiscard]] static date_time to_date_time(timestamp moment, int32_t offset);
            [[nodiscard]] static std::expected<timestamp, uint32_t> to_timestamp(const date_time &date);
            /// The same date and time, with the offset that the clock has at that moment.
            [[nodiscard]] static std::expected<date_time, uint32_t> with_local_offset(date_time date, offset_function get_offset);
            /// The date must be valid.
            [[nodiscard]] static weekday get_weekday(const date_time &date);
            /// The whole seconds since 1970, also before it.
            [[nodiscard]] static int64_t get_seconds(timestamp moment);
    };
} // shade

#endif //SHADE_CALENDAR_HPP
