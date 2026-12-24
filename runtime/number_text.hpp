//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_NUMBER_TEXT_HPP
#define SHADE_NUMBER_TEXT_HPP

#include <cmath>
#include <concepts>
#include <format>
#include <string>

namespace shade {
    /// The text of a number or `bool`, as in a conversion to a `string`. See /docs/language/types/primitive-types.md#strings.
    class number_text {
        public:
            [[nodiscard]] static std::string get(const std::integral auto value) {
                //also `true` and `false`
                return std::format("{}", value);
            }

            [[nodiscard]] static std::string get(const std::floating_point auto value) {
                //the sign of NaN has no meaning
                if (std::isnan(value)) {
                    return "nan";
                }

                auto text = std::format("{}", value);

                if (std::isfinite(value) && text.find_first_of(".e") == std::string::npos) {
                    text += ".0";
                }

                return text;
            }
    };
} // shade

#endif //SHADE_NUMBER_TEXT_HPP
