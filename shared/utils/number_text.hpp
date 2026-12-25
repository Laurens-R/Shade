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

namespace shade {
    /// The text of a number or `bool`, as in a conversion to a `string`. See /docs/language/types/primitive-types.md#strings.
    class number_text {
        private:
            using place = std::span<char, limits::loose_text_size>;

            //the sign, the digits, the point and an exponent such as `e-308`. The last two are the `.0` of a number without a point.
            static_assert(1 + std::numeric_limits<double>::max_digits10 + 1 + 5 + 2 <= limits::loose_text_size, "Every f64 must fit.");
            static_assert(1 + std::numeric_limits<uint64_t>::digits10 + 1 <= limits::loose_text_size, "Every integer must fit.");

            static size_t copy(const place target, const std::string_view text) noexcept {
                std::ranges::copy(text, target.begin());

                return text.length();
            }

        public:
            /// Writes the text without a null character, and returns its length. This needs no memory.
            static size_t write(const place target, const std::integral auto value) noexcept {
                return static_cast<size_t>(std::to_chars(target.data(), target.data() + target.size(), value).ptr - target.data());
            }

            static size_t write(const place target, const bool value) noexcept {
                return copy(target, value ? "true" : "false");
            }

            static size_t write(const place target, const std::floating_point auto value) noexcept {
                //the sign of NaN has no meaning
                if (std::isnan(value)) {
                    return copy(target, "nan");
                }

                char *end = std::to_chars(target.data(), target.data() + target.size(), value).ptr;

                if (std::isfinite(value) && std::string_view(target.data(), end).find_first_of(".e") == std::string_view::npos) {
                    *end++ = '.';
                    *end++ = '0';
                }

                return static_cast<size_t>(end - target.data());
            }

            [[nodiscard]] static std::string get(const auto value) {
                std::array<char, limits::loose_text_size> text;

                return {text.data(), write(text, value)};
            }
    };
} // shade

#endif //SHADE_NUMBER_TEXT_HPP
