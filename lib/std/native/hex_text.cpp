//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "hex_text.hpp"

#include <algorithm>

namespace shade {
    namespace {
        constexpr std::string_view digits = "0123456789abcdef";
    }

    std::string hex_text::get(const std::span<const uint8_t> bytes) {
        std::string text;
        text.reserve(bytes.size() * 2);

        for (const auto byte : bytes) {
            text += digits[byte >> 4];
            text += digits[byte & 0xF];
        }

        return text;
    }

    bool hex_text::read(const std::string_view text, const std::span<uint8_t> bytes) {
        if (text.size() != bytes.size() * 2 || !std::ranges::all_of(text, [](const char character) { return digits.contains(character); })) {
            return false;
        }

        for (size_t i = 0; i < bytes.size(); ++i) {
            bytes[i] = static_cast<uint8_t>(digits.find(text[i * 2]) << 4 | digits.find(text[i * 2 + 1]));
        }

        return true;
    }
} // shade
