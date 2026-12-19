#ifndef SHADE_TOKEN_KIND_HPP
#define SHADE_TOKEN_KIND_HPP

namespace shade {
    /**
     * @brief What a token is. The text alone does not tell: the string `"}"` has the same text as the symbol `}`.
     */
    enum class token_kind {
        /// An identifier or a keyword, including `true`, `false` and `null`.
        name,
        /// An integer or floating-point literal.
        number,
        /// A character literal. The text is the code point as a decimal number.
        character,
        /// The value of a string literal, without the quotes.
        string,
        /// An operator or punctuation, including the quotes around a string.
        symbol
    };
}

#endif //SHADE_TOKEN_KIND_HPP
