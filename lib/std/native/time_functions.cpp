//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "time_functions.hpp"

#include <chrono>
#include <cstdint>
#include <expected>
#include <stdexcept>
#include <string>
#include <string_view>

#include <runtime/reference.hpp>
#include <runtime/runtime.hpp>
#include <runtime/runtime_string.hpp>

#include "calendar.hpp"
#include "date_time.hpp"
#include "date_time_text.hpp"
#include "error_codes.hpp"
#include "error_report.hpp"
#include "local_time.hpp"

namespace shade {
    namespace {
        std::string_view get_text(const uint32_t code) {
            switch (code) {
                case error_codes::time::invalid_date: return "The date or time does not exist.";
                case error_codes::time::invalid_text: return "The text is not a date and time such as `2027-01-01T09:30:00Z`.";
                case error_codes::time::out_of_range: return "The date does not fit in a timestamp, which goes from the year 1677 to 2262.";
                case error_codes::time::skipped_time: return "The local clock skips this time.";
                default: throw std::logic_error("This is not an error of `std::time`.");
            }
        }

        /// The value, or its zero value after a failure.
        template <typename type>
        type report(runtime &runtime, const reference<uint32_t> &error_code, const reference<runtime_string> &error_text, const std::expected<type, uint32_t> &result) {
            if (!result) {
                error_report::write(runtime, error_code, error_text, result.error(), get_text(result.error()));
            }

            return result.value_or(type{});
        }

        /// For the functions that have no result to report a failure with.
        void require_valid(const date_time &date) {
            if (!calendar::is_valid(date)) {
                throw std::invalid_argument(std::string(get_text(error_codes::time::invalid_date)));
            }
        }

        template <typename clock>
        int64_t get_nanoseconds() {
            return std::chrono::duration_cast<std::chrono::nanoseconds>(clock::now().time_since_epoch()).count();
        }

        instant get_instant() {
            return {get_nanoseconds<std::chrono::steady_clock>()};
        }

        timestamp get_timestamp() {
            return {get_nanoseconds<std::chrono::system_clock>()};
        }

        date_time to_utc(const timestamp moment) {
            return calendar::to_date_time(moment, 0);
        }

        date_time to_local(const timestamp moment) {
            return calendar::to_date_time(moment, local_time::get_offset(calendar::get_seconds(moment)));
        }

        weekday get_weekday(const date_time date) {
            require_valid(date);

            return calendar::get_weekday(date);
        }

        runtime_string to_text(runtime &runtime, const date_time date) {
            require_valid(date);

            return runtime.create_string(date_time_text::get(date));
        }

        timestamp find_timestamp(runtime &runtime, const date_time date, const reference<uint32_t> error_code, const reference<runtime_string> error_text) {
            return report(runtime, error_code, error_text, calendar::to_timestamp(date));
        }

        date_time find_local_offset(runtime &runtime, const date_time date, const reference<uint32_t> error_code, const reference<runtime_string> error_text) {
            //without the cast, the function is overloaded on Windows
            constexpr auto get_offset = static_cast<calendar::offset_function>(&local_time::get_offset);

            return report(runtime, error_code, error_text, calendar::with_local_offset(date, get_offset));
        }

        date_time parse_text(runtime &runtime, const runtime_string text, const reference<uint32_t> error_code, const reference<runtime_string> error_text) {
            return report(runtime, error_code, error_text, date_time_text::parse(text.get_text()));
        }
    }

    void time_functions::add(runtime &runtime) {
        runtime.add_optional_struct<instant>("std::time::instant").field<&instant::nanoseconds>("nanoseconds");
        runtime.add_optional_struct<timestamp>("std::time::timestamp").field<&timestamp::nanoseconds>("nanoseconds");
        runtime.add_optional_struct<date_time>("std::time::date_time")
            .field<&date_time::year>("year")
            .field<&date_time::month>("month")
            .field<&date_time::day>("day")
            .field<&date_time::hour>("hour")
            .field<&date_time::minute>("minute")
            .field<&date_time::second>("second")
            .field<&date_time::nanosecond>("nanosecond")
            .field<&date_time::offset>("offset");
        runtime.add_optional_enum<weekday>("std::time::weekday");

        runtime.add_optional_function<&get_instant>("std::time::get_instant");
        runtime.add_optional_function<&get_timestamp>("std::time::get_timestamp");
        runtime.add_optional_function<&to_utc>("std::time::to_utc");
        runtime.add_optional_function<&to_local>("std::time::to_local");
        runtime.add_optional_function<&get_weekday>("std::time::get_weekday");
        runtime.add_optional_function<&to_text>("std::time::to_text");
        runtime.add_optional_function<&find_timestamp>("std::time::find_timestamp");
        runtime.add_optional_function<&find_local_offset>("std::time::find_local_offset");
        runtime.add_optional_function<&parse_text>("std::time::parse_text");
    }
} // shade
