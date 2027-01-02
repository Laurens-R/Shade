//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "quoted_text.hpp"

#include <format>

#include <shared/spelling.hpp>

namespace shade {
    std::string get_quoted_text(const std::string_view text) {
        constexpr char first_visible_character = ' ';
        constexpr char delete_character = '\x7F';
        std::string result(spelling::literals::literal_string_indicator);
        const auto add_escape = [&result](const char kind) {
            result += spelling::literals::literal_escape_indicator;
            result += kind;
        };

        for (const char character : text) {
            switch (character) {
                case '\n': add_escape(spelling::literals::escape_newline); break;
                case '\t': add_escape(spelling::literals::escape_tab); break;
                case '\r': add_escape(spelling::literals::escape_carriage_return); break;
                case '\0': add_escape(spelling::literals::escape_null); break;
                case spelling::literals::literal_escape_indicator.front():
                case spelling::literals::literal_string_indicator.front(): add_escape(character); break;
                default: {
                    const auto byte = static_cast<unsigned char>(character);

                    //the bytes of a character outside ASCII are written as they are
                    if (byte < first_visible_character || character == delete_character) {
                        result += std::format("{}{}{:02X}", spelling::literals::literal_escape_indicator, spelling::literals::escape_byte, byte);
                    } else {
                        result += character;
                    }
                }
            }
        }

        result += spelling::literals::literal_string_indicator;

        return result;
    }
} // shade
