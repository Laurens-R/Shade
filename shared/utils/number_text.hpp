//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_NUMBER_TEXT_HPP
#define SHADE_NUMBER_TEXT_HPP

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>

#include <shared/limits.hpp>
#include <shared/spelling.hpp>

namespace shade {
    /// The text of a number or `bool`, as in a conversion to a `string`. See /docs/language/types/primitive-types.md#strings.
    class number_text {
        private:
            using place = std::span<char, limits::loose_text_size>;

            /// The exponents of the numbers that are written in full: from 0.0001 up to 1e16.
            static constexpr int32_t lowest_full_exponent = -4;
            static constexpr int32_t highest_full_exponent = 15;

            //the sign, the digits, the point and an exponent such as `e-308`
            static_assert(1 + std::numeric_limits<double>::max_digits10 + 1 + 5 <= limits::loose_text_size, "Every f64 with an exponent must fit.");
            //the sign, `0.`, the zeros after it and the digits
            static_assert(1 + 2 + (-lowest_full_exponent - 1) + std::numeric_limits<double>::max_digits10 <= limits::loose_text_size, "Every f64 below 1 must fit.");
            //the sign, the digits with the zeros after them, and `.0`
            static_assert(1 + std::max(highest_full_exponent + 1, std::numeric_limits<double>::max_digits10) + 2 <= limits::loose_text_size, "Every other f64 must fit.");
            static_assert(1 + std::numeric_limits<uint64_t>::digits10 + 1 <= limits::loose_text_size, "Every integer must fit.");

            static size_t copy(const place target, const std::string_view text) noexcept {
                std::ranges::copy(text, target.begin());

                return text.length();
            }

            /// Writes a number without its exponent. The digits are those of the number, without a point.
            static size_t write_in_full(const place target, const bool is_negative, const std::string_view digits, const int32_t exponent) noexcept {
                size_t length = 0;

                const auto add = [&target, &length](const std::string_view text) {
                    std::ranges::copy(text, target.begin() + static_cast<std::ptrdiff_t>(length));
                    length += text.length();
                };

                const auto add_zeros = [&target, &length](const size_t count) {
                    std::ranges::fill(target.subspan(length, count), '0');
                    length += count;
                };

                if (is_negative) {
                    add("-");
                }

                if (exponent < 0) {
                    add("0.");
                    add_zeros(static_cast<size_t>(-exponent - 1));
                    add(digits);

                    return length;
                }

                const size_t whole_digit_count = static_cast<size_t>(exponent) + 1;
                add(digits.substr(0, whole_digit_count));

                if (digits.length() <= whole_digit_count) {
                    add_zeros(whole_digit_count - digits.length());
                    add(".0");
                } else {
                    add(".");
                    add(digits.substr(whole_digit_count));
                }

                return length;
            }

        public:
            /// Writes the text without a null character, and returns its length. This needs no memory.
            static size_t write(const place target, const std::integral auto value) noexcept {
                return static_cast<size_t>(std::to_chars(target.data(), target.data() + target.size(), value).ptr - target.data());
            }

            static size_t write(const place target, const bool value) noexcept {
                return copy(target, value ? spelling::literals::keyword_true : spelling::literals::keyword_false);
            }

            static size_t write(const place target, const std::floating_point auto value) noexcept {
                //the sign of NaN has no meaning
                if (std::isnan(value)) {
                    return copy(target, "nan");
                }

                if (std::isinf(value)) {
                    return copy(target, value < 0 ? "-inf" : "inf");
                }

                //this form always has the fewest digits, and the one without an exponent does not
                std::array<char, limits::loose_text_size> memory;
                const char *const end = std::to_chars(memory.data(), memory.data() + memory.size(), value, std::chars_format::scientific).ptr;
                const std::string_view text(memory.data(), end);

                const size_t exponent_index = text.find('e');
                const bool is_exponent_positive = text[exponent_index + 1] == '+';
                int32_t exponent = 0;
                std::from_chars(text.data() + exponent_index + (is_exponent_positive ? 2 : 1), end, exponent);

                if (exponent < lowest_full_exponent || exponent > highest_full_exponent) {
                    return copy(target, text);
                }

                const bool is_negative = text.front() == '-';
                const size_t first_digit_index = is_negative ? 1 : 0;

                //the digit before the point moves to the place of the point, so that all digits are next to each other
                if (exponent_index > first_digit_index + 1) {
                    memory[first_digit_index + 1] = memory[first_digit_index];

                    return write_in_full(target, is_negative, text.substr(first_digit_index + 1, exponent_index - first_digit_index - 1), exponent);
                }

                return write_in_full(target, is_negative, text.substr(first_digit_index, 1), exponent);
            }

            [[nodiscard]] static std::string get(const auto value) {
                std::array<char, limits::loose_text_size> text;

                return {text.data(), write(text, value)};
            }
    };
} // shade

#endif //SHADE_NUMBER_TEXT_HPP
