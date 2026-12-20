#ifndef SHADE_UNICODE_HPP
#define SHADE_UNICODE_HPP

#include <cstddef>
#include <optional>
#include <string_view>

#include "cstring.hpp"

namespace shade {
    /// One character that was read from UTF-8 text.
    struct decoded_character {
        /// The Unicode code point of the character.
        char32_t code_point;
        /// The number of bytes the character occupies in the text.
        size_t byte_count;
    };

    /// Conversions between Unicode code points and UTF-8 text.
    class unicode {
        public:
            /// Whether a Unicode character can have this code point: at most 10FFFF, and not a surrogate.
            [[nodiscard]] static auto is_valid_code_point(char32_t code_point) -> bool;

            /// Read the first character of `text`. Empty if `text` does not start with valid UTF-8.
            [[nodiscard]] static auto decode_first_character(std::string_view text) -> std::optional<decoded_character>;

            /// Append the UTF-8 bytes of `code_point`, which must be valid, to `target`.
            static auto append_character(cstring &target, char32_t code_point) -> void;
    };
} // shade

#endif //SHADE_UNICODE_HPP
