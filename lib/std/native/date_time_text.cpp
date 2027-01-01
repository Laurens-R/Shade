//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "date_time_text.hpp"

#include <format>

#include "calendar.hpp"
#include "error_codes.hpp"

namespace shade {
    namespace {
        constexpr int32_t seconds_per_minute = 60;
        constexpr int32_t minutes_per_hour = 60;
        constexpr size_t fraction_digits = 9;

        std::string get_fraction(const int32_t nanosecond) {
            if (nanosecond == 0) {
                return "";
            }

            if (nanosecond % 1'000'000 == 0) {
                return std::format(".{:03}", nanosecond / 1'000'000);
            }

            return nanosecond % 1'000 == 0 ? std::format(".{:06}", nanosecond / 1'000) : std::format(".{:09}", nanosecond);
        }

        std::string get_offset(const int32_t offset) {
            //C++ rounds to zero, and a negative offset must be rounded down
            const auto minutes = offset / seconds_per_minute - (offset % seconds_per_minute < 0 ? 1 : 0);

            if (minutes == 0) {
                return "Z";
            }

            const auto distance = minutes < 0 ? -minutes : minutes;

            return std::format("{}{:02}:{:02}", minutes < 0 ? '-' : '+', distance / minutes_per_hour, distance % minutes_per_hour);
        }

        /// Reads a text from left to right. After the first part that is different, nothing is read anymore.
        class text_reader {
            private:
                std::string_view p_text;
                bool p_is_correct = true;

            public:
                explicit text_reader(const std::string_view text) : p_text(text) {
                }

                /// Whether everything was correct, and nothing is left.
                [[nodiscard]] bool is_finished() const {
                    return p_is_correct && p_text.empty();
                }

                [[nodiscard]] bool starts_with_digit() const {
                    return !p_text.empty() && p_text.front() >= '0' && p_text.front() <= '9';
                }

                /// Reads the character if it is the next one.
                bool try_read(const char character) {
                    if (!p_is_correct || !p_text.starts_with(character)) {
                        return false;
                    }

                    p_text.remove_prefix(1);

                    return true;
                }

                void read(const char character) {
                    p_is_correct = try_read(character);
                }

                int32_t read_digit() {
                    if (!p_is_correct || !starts_with_digit()) {
                        p_is_correct = false;

                        return 0;
                    }

                    const auto digit = p_text.front() - '0';
                    p_text.remove_prefix(1);

                    return digit;
                }

                int32_t read_number(const size_t digits) {
                    int32_t number = 0;

                    for (size_t i = 0; i < digits; ++i) {
                        number = number * 10 + read_digit();
                    }

                    return number;
                }

                /// The digits after the point, as if there are always nine.
                int32_t read_fraction() {
                    auto number = read_digit();

                    for (size_t i = 1; i < fraction_digits; ++i) {
                        number = number * 10 + (starts_with_digit() ? read_digit() : 0);
                    }

                    return number;
                }
        };
    }

    std::string date_time_text::get(const date_time &date) {
        return std::format("{:04}-{:02}-{:02}T{:02}:{:02}:{:02}{}{}", date.year, date.month, date.day, date.hour, date.minute, date.second, get_fraction(date.nanosecond), get_offset(date.offset));
    }

    std::expected<date_time, uint32_t> date_time_text::parse(const std::string_view text) {
        text_reader reader(text);
        date_time date;
        int32_t offset_minute = 0;

        date.year = reader.read_number(4);
        reader.read('-');
        date.month = reader.read_number(2);
        reader.read('-');
        date.day = reader.read_number(2);

        if (!reader.try_read(' ')) {
            reader.read('T');
        }

        date.hour = reader.read_number(2);
        reader.read(':');
        date.minute = reader.read_number(2);
        reader.read(':');
        date.second = reader.read_number(2);

        if (reader.try_read('.')) {
            date.nanosecond = reader.read_fraction();
        }

        if (!reader.try_read('Z')) {
            const bool is_behind = reader.try_read('-');

            if (!is_behind) {
                reader.read('+');
            }

            const auto offset_hour = reader.read_number(2);
            reader.read(':');
            offset_minute = reader.read_number(2);
            const auto offset = (offset_hour * minutes_per_hour + offset_minute) * seconds_per_minute;
            date.offset = is_behind ? -offset : offset;
        }

        if (!reader.is_finished()) {
            return std::unexpected(error_codes::time::invalid_text);
        }

        //the minutes of the offset are not a field of the date, so they are checked here
        if (offset_minute >= minutes_per_hour || !calendar::is_valid(date)) {
            return std::unexpected(error_codes::time::invalid_date);
        }

        return date;
    }
} // shade
