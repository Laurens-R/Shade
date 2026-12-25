//
// Created by Laurens Ruijtenberg on 08/11/2026.
//

#ifndef SHADE_LANGUAGE_TOKEN_HPP
#define SHADE_LANGUAGE_TOKEN_HPP

#include <cstddef>
#include <cstdint>
#include <string_view>

#include <shared/utils/cstring.hpp>

#include "../lang/symbol_utils.hpp"
#include "token_kind.hpp"

namespace shade {
    /// The characters of a text as one number, or 0 if it is empty or has more than 8 characters. Comparing these is faster than comparing texts.
    constexpr uint64_t get_spelling_key(const std::string_view text) {
        if (text.length() > sizeof(uint64_t)) {
            return 0;
        }

        uint64_t key = 0;

        for (const char character : text) {
            key = key << 8 | static_cast<unsigned char>(character);
        }

        return key;
    }

    /// A single lexed token: its text and kind, plus the 1-based source position for diagnostics.
    /// The text and kind must not change afterwards, see /docs/compiler/parser/code-map.md#recognising-a-token.
    struct language_token {
        size_t line;
        size_t column;
        cstring text;
        token_kind kind;
        /// Whether the token can be a name, so it is not a keyword.
        bool is_identifier;
        uint64_t spelling_key;

        /// The source line and the source column both start at 1.
        language_token(const cstring &token_text, const token_kind kind_of_token, const size_t source_line, const size_t source_column)
            : line(source_line), column(source_column), text(token_text), kind(kind_of_token), is_identifier(kind_of_token == token_kind::name && symbol_utils::is_valid_identifier(token_text)), spelling_key(get_spelling_key(token_text.to_std_string_view())) {
        }

        /// Whether this is the given keyword or symbol. Never true for a literal with the same text.
        [[nodiscard]] bool has_spelling(const std::string_view spelling) const {
            if (kind != token_kind::name && kind != token_kind::symbol) {
                return false;
            }

            return spelling_key == get_spelling_key(spelling) && (spelling_key != 0 || text == spelling);
        }
    };
} // shade

#endif //SHADE_LANGUAGE_TOKEN_HPP
