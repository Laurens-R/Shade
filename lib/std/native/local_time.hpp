//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_LOCAL_TIME_HPP
#define SHADE_LOCAL_TIME_HPP

#include <cstdint>

#ifdef PLATFORM_WINDOWS
#include <string_view>
#endif

namespace shade {
    /// The time zone of the computer. Each operating system has its own implementation in `platform`. See /docs/runtime/standard-library/time.md#in-c.
    class local_time {
        public:
            /// The seconds that the clock is ahead of UTC, at a number of seconds since 1970 in UTC.
            [[nodiscard]] static int32_t get_offset(int64_t seconds);

#ifdef PLATFORM_WINDOWS
            /// The same for another zone, such as `W. Europe Standard Time`. Only for tests, because a process cannot change its zone on Windows.
            [[nodiscard]] static int32_t get_offset(int64_t seconds, std::wstring_view zone);
#endif
    };
} // shade

#endif //SHADE_LOCAL_TIME_HPP
