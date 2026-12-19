//
// Created by Laurens Ruijtenberg on 08/11/2026.
//

#ifndef SHADE_LANGUAGE_TOKEN_HPP
#define SHADE_LANGUAGE_TOKEN_HPP

#include <cstdint>
#include <shared/utils/cstring.hpp>

namespace shade {
    /**
     * @brief A single lexed token: its text plus the 1-based source position for diagnostics.
     */
    struct language_token {
        size_t  line;
        size_t  column;
        cstring text;

        /// @brief An empty token at position (0, 0).
        language_token()
            : line(0), column(0), text(cstring::empty()) {
        }

        /**
         * @brief A single-character token.
         * @param c            The token character.
         * @param sourceLine   1-based source line.
         * @param sourceColumn 1-based source column.
         */
        language_token(char c, size_t sourceLine, size_t sourceColumn)
            : line(sourceLine), column(sourceColumn), text(c) {
        }

        /**
         * @brief A multi-character token.
         * @param str          The token text.
         * @param sourceLine   1-based source line.
         * @param sourceColumn 1-based source column.
         */
        language_token(const cstring& str, size_t sourceLine, size_t sourceColumn)
            : line(sourceLine), column(sourceColumn), text(str) {
        }
    };
}

#endif //SHADE_LANGUAGE_TOKEN_HPP
