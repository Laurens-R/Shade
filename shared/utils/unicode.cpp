#include "unicode.hpp"

#include <bit>
#include <cstdint>
#include <cstring>

namespace shade {
    namespace {
        /// The highest bit of each byte in a word. ASCII characters do not have it.
        constexpr std::uint64_t highest_bits = 0x8080'8080'8080'8080;

        /// Eight bytes at any address.
        std::uint64_t read_word(const char *const bytes) {
            std::uint64_t word = 0;
            std::memcpy(&word, bytes, sizeof(word));

            return word;
        }
    }

    auto unicode::is_valid_code_point(const char32_t code_point) -> bool {
        const bool is_surrogate = code_point >= first_surrogate && code_point <= last_surrogate;
        return code_point <= largest_code_point && !is_surrogate;
    }

    auto unicode::replace_invalid_code_point(const char32_t code_point) -> char32_t {
        return is_valid_code_point(code_point) ? code_point : replacement_character;
    }

    auto unicode::read_sequence(const std::string_view text) -> byte_sequence {
        const auto first_byte = static_cast<std::uint8_t>(text[0]);

        if (first_byte < 0x80) {
            return {.code_point = first_byte, .byte_count = 1, .is_valid = true};
        }

        size_t byte_count = 0;
        char32_t code_point = 0;
        //only the second byte can make a character overlong, a surrogate or too large, so its limits depend on the first one
        std::uint8_t lowest_byte = 0x80;
        std::uint8_t highest_byte = 0xBF;

        if (first_byte >= 0xC2 && first_byte <= 0xDF) {
            byte_count = 2;
            code_point = first_byte & 0x1F;
        } else if (first_byte >= 0xE0 && first_byte <= 0xEF) {
            byte_count = 3;
            code_point = first_byte & 0x0F;

            if (first_byte == 0xE0) {
                lowest_byte = 0xA0;
            } else if (first_byte == 0xED) {
                highest_byte = 0x9F;
            }
        } else if (first_byte >= 0xF0 && first_byte <= 0xF4) {
            byte_count = 4;
            code_point = first_byte & 0x07;

            if (first_byte == 0xF0) {
                lowest_byte = 0x90;
            } else if (first_byte == 0xF4) {
                highest_byte = 0x8F;
            }
        } else {
            return {.code_point = replacement_character, .byte_count = 1, .is_valid = false};
        }

        for (size_t index = 1; index < byte_count; ++index) {
            const auto next_byte = index < text.length() ? static_cast<std::uint8_t>(text[index]) : std::uint8_t{0};

            if (next_byte < lowest_byte || next_byte > highest_byte) {
                return {.code_point = replacement_character, .byte_count = index, .is_valid = false};
            }

            code_point = (code_point << 6) | (next_byte & 0x3F);
            lowest_byte = 0x80;
            highest_byte = 0xBF;
        }

        return {.code_point = code_point, .byte_count = byte_count, .is_valid = true};
    }

    auto unicode::decode_first_character(const std::string_view text) -> std::optional<decoded_character> {
        if (text.empty()) {
            return std::nullopt;
        }

        const auto sequence = read_sequence(text);

        if (!sequence.is_valid) {
            return std::nullopt;
        }

        return decoded_character{sequence.code_point, sequence.byte_count};
    }

    auto unicode::read_first_character(const std::string_view text) -> decoded_character {
        if (text.empty()) {
            return {.code_point = replacement_character, .byte_count = 0};
        }

        const auto sequence = read_sequence(text);

        return {.code_point = sequence.code_point, .byte_count = sequence.byte_count};
    }

    auto unicode::encode_character(const char32_t code_point) -> encoded_character {
        const auto get_continuation_byte = [&](const unsigned int shift) {
            return static_cast<char>(0x80 | ((code_point >> shift) & 0x3F));
        };

        if (code_point < 0x80) {
            return {.bytes = {static_cast<char>(code_point)}, .byte_count = 1};
        }

        if (code_point < 0x800) {
            return {.bytes = {static_cast<char>(0xC0 | (code_point >> 6)), get_continuation_byte(0)}, .byte_count = 2};
        }

        if (code_point < 0x10000) {
            return {.bytes = {static_cast<char>(0xE0 | (code_point >> 12)), get_continuation_byte(6), get_continuation_byte(0)}, .byte_count = 3};
        }

        return {.bytes = {static_cast<char>(0xF0 | (code_point >> 18)), get_continuation_byte(12), get_continuation_byte(6), get_continuation_byte(0)}, .byte_count = 4};
    }

    auto unicode::append_character(cstring &target, const char32_t code_point) -> void {
        const auto character = encode_character(code_point);

        for (size_t index = 0; index < character.byte_count; ++index) {
            target.append(character.bytes[index]);
        }
    }

    auto unicode::count_characters(std::string_view text) -> std::optional<size_t> {
        size_t character_count = 0;

        while (!text.empty()) {
            if (text.length() >= sizeof(std::uint64_t) && (read_word(text.data()) & highest_bits) == 0) {
                character_count += sizeof(std::uint64_t);
                text.remove_prefix(sizeof(std::uint64_t));
                continue;
            }

            const auto sequence = read_sequence(text);

            if (!sequence.is_valid) {
                return std::nullopt;
            }

            ++character_count;
            text.remove_prefix(sequence.byte_count);
        }

        return character_count;
    }

    auto unicode::find_character(const std::string_view text, const size_t index) -> size_t {
        size_t position = 0;
        //the characters before the wanted one that have not been passed yet
        size_t remaining_characters = index;

        while (text.length() - position >= sizeof(std::uint64_t)) {
            const auto word = read_word(text.data() + position);
            //a byte that continues a character has the highest bit, but not the one below it
            const auto continuation_bytes = word & ~(word << 1) & highest_bits;
            const size_t starting_bytes = sizeof(std::uint64_t) - static_cast<size_t>(std::popcount(continuation_bytes));

            if (starting_bytes > remaining_characters) {
                break;
            }

            remaining_characters -= starting_bytes;
            position += sizeof(std::uint64_t);
        }

        for (; position < text.length(); ++position) {
            if ((static_cast<std::uint8_t>(text[position]) & 0xC0) == 0x80) {
                continue;
            }

            if (remaining_characters == 0) {
                break;
            }

            --remaining_characters;
        }

        return position;
    }

    auto unicode::read_character(const std::string_view text, const size_t index) -> char32_t {
        return read_first_character(text.substr(find_character(text, index))).code_point;
    }

    auto unicode::get_size_with_replacements(std::string_view text) -> text_size {
        text_size size;

        while (!text.empty()) {
            const auto character = read_first_character(text);
            size.byte_count += encode_character(character.code_point).byte_count;
            ++size.character_count;
            text.remove_prefix(character.byte_count);
        }

        return size;
    }

    auto unicode::copy_with_replacements(std::string_view text, char *target) -> void {
        while (!text.empty()) {
            const auto character = read_first_character(text);
            const auto encoded = encode_character(character.code_point);
            std::memcpy(target, encoded.bytes.data(), encoded.byte_count);
            target += encoded.byte_count;
            text.remove_prefix(character.byte_count);
        }
    }
} // shade
