//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_HEX_TEXT_HPP
#define SHADE_HEX_TEXT_HPP

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace shade {
    /// Bytes as text, with two hexadecimal digits for each.
    class hex_text {
        public:
            [[nodiscard]] static std::string get(std::span<const uint8_t> bytes);

            /// False if the text is not exactly as long as the bytes, or has something else than digits in lower case.
            [[nodiscard]] static bool read(std::string_view text, std::span<uint8_t> bytes);
    };
} // shade

#endif //SHADE_HEX_TEXT_HPP
