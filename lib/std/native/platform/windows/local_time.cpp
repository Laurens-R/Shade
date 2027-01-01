//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "../../local_time.hpp"

#include <algorithm>
#include <stdexcept>
#include <system_error>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace shade {
    namespace {
        /// Windows counts in steps of 100 nanoseconds since 1601.
        constexpr int64_t steps_per_second = 10'000'000;
        constexpr int64_t seconds_from_1601_to_1970 = 11'644'473'600;
        constexpr int64_t seconds_per_day = 24 * 60 * 60;

        void check(const BOOL is_successful) {
            if (is_successful == 0) {
                throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "The local time cannot be read");
            }
        }

        /// Without a zone, that of the computer is used.
        int32_t find_offset(const int64_t seconds, const DYNAMIC_TIME_ZONE_INFORMATION *const zone) {
            //Windows has no earlier dates. The local time can be a day earlier than that in UTC.
            const auto moment = std::max(seconds + seconds_from_1601_to_1970, seconds_per_day);
            const ULARGE_INTEGER steps = {.QuadPart = static_cast<ULONGLONG>(moment * steps_per_second)};
            const FILETIME time = {.dwLowDateTime = steps.LowPart, .dwHighDateTime = steps.HighPart};
            SYSTEMTIME utc;
            SYSTEMTIME local;
            FILETIME local_file_time;
            check(FileTimeToSystemTime(&time, &utc));
            check(SystemTimeToTzSpecificLocalTimeEx(zone, &utc, &local));
            check(SystemTimeToFileTime(&local, &local_file_time));
            ULARGE_INTEGER local_steps;
            local_steps.LowPart = local_file_time.dwLowDateTime;
            local_steps.HighPart = local_file_time.dwHighDateTime;

            return static_cast<int32_t>(static_cast<int64_t>(local_steps.QuadPart) / steps_per_second - moment);
        }
    }

    int32_t local_time::get_offset(const int64_t seconds) {
        return find_offset(seconds, nullptr);
    }

    int32_t local_time::get_offset(const int64_t seconds, const std::wstring_view zone) {
        DYNAMIC_TIME_ZONE_INFORMATION information;

        for (DWORD i = 0; EnumDynamicTimeZoneInformation(i, &information) == ERROR_SUCCESS; ++i) {
            if (zone == information.TimeZoneKeyName) {
                return find_offset(seconds, &information);
            }
        }

        throw std::invalid_argument("The time zone does not exist.");
    }
} // shade
