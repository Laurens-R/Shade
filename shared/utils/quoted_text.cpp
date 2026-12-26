//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "quoted_text.hpp"

#include <format>

namespace shade {
    std::string get_quoted_text(const std::string_view text) {
        constexpr char first_visible_character = ' ';
        constexpr char delete_character = '\x7F';
        std::string result = "\"";

        for (const char character : text) {
            switch (character) {
                case '\n': result += "\\n"; break;
                case '\t': result += "\\t"; break;
                case '\r': result += "\\r"; break;
                case '\0': result += "\\0"; break;
                case '\\': result += "\\\\"; break;
                case '"': result += "\\\""; break;
                default: {
                    const auto byte = static_cast<unsigned char>(character);

                    //the bytes of a character outside ASCII are written as they are
                    if (byte < first_visible_character || character == delete_character) {
                        result += std::format("\\x{:02X}", byte);
                    } else {
                        result += character;
                    }
                }
            }
        }

        return result + "\"";
    }
} // shade
