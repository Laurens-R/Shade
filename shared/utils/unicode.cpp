#include "unicode.hpp"

#include <cstdint>

namespace shade {
    auto unicode::is_valid_code_point(const char32_t code_point) -> bool {
        const bool is_surrogate = code_point >= 0xD800 && code_point <= 0xDFFF;
        return code_point <= 0x10FFFF && !is_surrogate;
    }

    auto unicode::decode_first_character(const std::string_view text) -> std::optional<decoded_character> {
        if (text.empty()) {
            return std::nullopt;
        }

        const auto first_byte = static_cast<std::uint8_t>(text[0]);

        if (first_byte < 0x80) {
            return decoded_character{first_byte, 1};
        }

        size_t byte_count = 0;
        char32_t code_point = 0;
        //the lowest code point that needs this number of bytes: anything below it is an invalid, overlong form.
        char32_t lowest_code_point = 0;

        if ((first_byte & 0xE0) == 0xC0) {
            byte_count = 2;
            code_point = first_byte & 0x1F;
            lowest_code_point = 0x80;
        } else if ((first_byte & 0xF0) == 0xE0) {
            byte_count = 3;
            code_point = first_byte & 0x0F;
            lowest_code_point = 0x800;
        } else if ((first_byte & 0xF8) == 0xF0) {
            byte_count = 4;
            code_point = first_byte & 0x07;
            lowest_code_point = 0x10000;
        } else {
            return std::nullopt;
        }

        if (text.length() < byte_count) {
            return std::nullopt;
        }

        for (size_t index = 1; index < byte_count; ++index) {
            const auto next_byte = static_cast<std::uint8_t>(text[index]);

            if ((next_byte & 0xC0) != 0x80) {
                return std::nullopt;
            }

            code_point = (code_point << 6) | (next_byte & 0x3F);
        }

        if (code_point < lowest_code_point || !is_valid_code_point(code_point)) {
            return std::nullopt;
        }

        return decoded_character{code_point, byte_count};
    }

    auto unicode::append_character(cstring &target, const char32_t code_point) -> void {
        const auto append_continuation_byte = [&](const unsigned int shift) {
            target.append(static_cast<char>(0x80 | ((code_point >> shift) & 0x3F)));
        };

        if (code_point < 0x80) {
            target.append(static_cast<char>(code_point));
        } else if (code_point < 0x800) {
            target.append(static_cast<char>(0xC0 | (code_point >> 6)));
            append_continuation_byte(0);
        } else if (code_point < 0x10000) {
            target.append(static_cast<char>(0xE0 | (code_point >> 12)));
            append_continuation_byte(6);
            append_continuation_byte(0);
        } else {
            target.append(static_cast<char>(0xF0 | (code_point >> 18)));
            append_continuation_byte(12);
            append_continuation_byte(6);
            append_continuation_byte(0);
        }
    }
} // shade
