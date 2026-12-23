//
// Created by Laurens Ruijtenberg on 08/11/2026.
//

#ifndef SHADE_LANGUAGE_TOKEN_HPP
#define SHADE_LANGUAGE_TOKEN_HPP

#include <cstddef>

#include <shared/utils/cstring.hpp>

#include "token_kind.hpp"

namespace shade {
    /// A single lexed token: its text and kind, plus the 1-based source position for diagnostics.
    struct language_token {
        size_t line;
        size_t column;
        cstring text;
        token_kind kind;

        /// The source line and the source column both start at 1.
        language_token(const cstring &token_text, const token_kind kind_of_token, const size_t source_line, const size_t source_column)
            : line(source_line), column(source_column), text(token_text), kind(kind_of_token) {
        }

        /// Whether this is the given keyword or symbol. Never true for a literal with the same text. Accepts every type of text, so that none has to be converted.
        [[nodiscard]] auto has_spelling(const auto &spelling) const -> bool {
            return (kind == token_kind::name || kind == token_kind::symbol) && text == spelling;
        }
    };
} // shade

#endif //SHADE_LANGUAGE_TOKEN_HPP
