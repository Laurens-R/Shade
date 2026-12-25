#ifndef SHADE_UNICODE_HPP
#define SHADE_UNICODE_HPP

#include <array>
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

    /// One character as UTF-8.
    struct encoded_character {
        /// Only the first `byte_count` bytes belong to the character.
        std::array<char, 4> bytes{};
        size_t byte_count = 0;
    };

    /// How long a text is.
    struct text_size {
        size_t byte_count = 0;
        size_t character_count = 0;

        bool operator==(const text_size &) const = default;
    };

    /// Conversions between Unicode code points and UTF-8 text.
    class unicode {
        private:
            /// The bytes at the start of a text that belong together: one character, or bytes that cannot be the start of one.
            struct byte_sequence {
                char32_t code_point;
                size_t byte_count;
                bool is_valid;
            };

            /// The text cannot be empty. If it does not start with a character, the bytes are those that Unicode recommends to replace by one replacement character: the longest start of a character, or otherwise one byte.
            [[nodiscard]] static auto read_sequence(std::string_view text) -> byte_sequence;

        public:
            /// The largest code point of a character.
            static constexpr char32_t largest_code_point = 0x10FFFF;
            /// The code points from here to `last_surrogate` are no characters. UTF-16 uses them.
            static constexpr char32_t first_surrogate = 0xD800;
            static constexpr char32_t last_surrogate = 0xDFFF;
            /// Takes the place of something that is no character.
            static constexpr char32_t replacement_character = 0xFFFD;

            /// Whether a Unicode character can have this code point: at most 10FFFF, and not a surrogate.
            [[nodiscard]] static auto is_valid_code_point(char32_t code_point) -> bool;

            /// The code point itself if it is valid, and otherwise the replacement character.
            [[nodiscard]] static auto replace_invalid_code_point(char32_t code_point) -> char32_t;

            /// Read the first character of `text`. Empty if `text` does not start with valid UTF-8.
            [[nodiscard]] static auto decode_first_character(std::string_view text) -> std::optional<decoded_character>;

            /// Read the first character of `text`, or a replacement character for the bytes that must be replaced by one. It only has 0 bytes if `text` is empty.
            [[nodiscard]] static auto read_first_character(std::string_view text) -> decoded_character;

            /// The UTF-8 bytes of `code_point`, which must be valid.
            [[nodiscard]] static auto encode_character(char32_t code_point) -> encoded_character;

            /// Append the UTF-8 bytes of `code_point`, which must be valid, to `target`.
            static auto append_character(cstring &target, char32_t code_point) -> void;

            /// The number of characters. Empty if any part of `text` is not valid UTF-8.
            [[nodiscard]] static auto count_characters(std::string_view text) -> std::optional<size_t>;

            /// The place of the first byte of a character in a valid text, or the length of the text if it has fewer characters.
            [[nodiscard]] static auto find_character(std::string_view text, size_t index) -> size_t;

            /// The code point of the character with this index in a valid text, which must have that many characters.
            [[nodiscard]] static auto read_character(std::string_view text, size_t index) -> char32_t;

            /// The size of `text` after `copy_with_replacements`.
            [[nodiscard]] static auto get_size_with_replacements(std::string_view text) -> text_size;

            /// Copy `text` to `target`, with a replacement character for each sequence of bytes that is not valid. See /docs/runtime/strings.md#valid-utf-8.
            static auto copy_with_replacements(std::string_view text, char *target) -> void;
    };
} // shade

#endif //SHADE_UNICODE_HPP
