//
// Created by Laurens Ruijtenberg on 08/11/2026.
//

#ifndef SHADE_LANGUAGE_TOKEN_HPP
#define SHADE_LANGUAGE_TOKEN_HPP

#include <cstddef>

#include <shared/utils/cstring.hpp>

#include "token_kind.hpp"

namespace shade {
    /**
     * @brief A single lexed token: its text and kind, plus the 1-based source position for diagnostics.
     */
    struct language_token {
        size_t     line;
        size_t     column;
        cstring    text;
        token_kind kind;

        /**
         * @param token_text    The token text.
         * @param kind_of_token What the token is.
         * @param source_line   1-based source line.
         * @param source_column 1-based source column.
         */
        language_token(const cstring& token_text, const token_kind kind_of_token, const size_t source_line, const size_t source_column)
            : line(source_line), column(source_column), text(token_text), kind(kind_of_token) {
        }

        /// @brief Whether this is the given keyword or symbol. Never true for a literal with the same text.
        [[nodiscard]] auto has_spelling(const cstring& spelling) const -> bool {
            return (kind == token_kind::name || kind == token_kind::symbol) && text == spelling;
        }
    };
}

#endif //SHADE_LANGUAGE_TOKEN_HPP
