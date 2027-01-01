//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_DATE_TIME_TEXT_HPP
#define SHADE_DATE_TIME_TEXT_HPP

#include <cstdint>
#include <expected>
#include <string>
#include <string_view>

#include "date_time.hpp"

namespace shade {
    /// The text of a date in the form of ISO 8601. See /docs/runtime/standard-library/time.md#dates.
    class date_time_text {
        public:
            /// The date must be valid.
            [[nodiscard]] static std::string get(const date_time &date);
            /// Fails with `invalid_text` or `invalid_date`.
            [[nodiscard]] static std::expected<date_time, uint32_t> parse(std::string_view text);
    };
} // shade

#endif //SHADE_DATE_TIME_TEXT_HPP
