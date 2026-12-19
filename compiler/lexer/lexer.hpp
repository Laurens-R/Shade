#ifndef CLAW_TOKENIZER_HPP
#define CLAW_TOKENIZER_HPP

#include <vector>
#include <unordered_set>
#include <unordered_map>

#include "../../shared/utils/cstring.hpp"
#include "../compilecontext.hpp"
#include "language_token.hpp"

namespace shade {
    constexpr std::uint32_t TOKENIZERSTATE_NONE           = 0b00000;
    constexpr std::uint32_t TOKENIZERSTATE_INTOKEN        = 0b00001;
    constexpr std::uint32_t TOKENIZERSTATE_INSTRING       = 0b00010;
    /// In a `//` line comment (until the next '\n') or a `/* … */` block comment (until '*/'). While set,
    /// every character is discarded and never tokenized — so a `"` inside a comment can't open a string.
    constexpr std::uint32_t TOKENIZERSTATE_INLINECOMMENT  = 0b00100;
    constexpr std::uint32_t TOKENIZERSTATE_INBLOCKCOMMENT = 0b01000;

    /**
     * @brief Tokenizes Claw source text into a LanguageToken stream.
     *
     * Both comment forms (line comments and block comments) are discarded during lexing: once a comment
     * opens, every character is thrown away until it closes, so nothing inside a comment is tokenized (a
     * double-quote in a comment can never open a phantom string literal). The terminating newline of a
     * line comment is still emitted as a token.
     */
    class lexer {
    public:
        static inline std::unordered_set<char> _delimiters = {
            ' ', '\t', '\r'
        };

        static inline std::unordered_set<char> _special_symbols = {
            '{', '}', '+', '-', '/', '*', '(', ')', '\'', '|', '&', '$', '!', '?', '@', ';', '[', ']', '\\', '^', '=',
            ',', '%', '<', '>', '~'
        };

        static inline std::unordered_set<char> _ignored_symbols = {
            '\n'
        };

        static inline std::unordered_map<char, std::vector<cstring>> _extended_tokens = {
            {'&', {"&&", "&="}},
            {'|', {"||", "|="}},
            {'=', {"=="}},
            {'<', {"<=", "<-"}}, // `<-` is the move operator (transfer + invalidate source)
            {'>', {">="}},
            {'!', {"!="}},
            {'/', {"/*", "//", "/="}},
            {'*', {"*/", "*="}},
            {'%', {"%="}},
            {'^', {"^="}},
            {'[', {"[]"}},
            {'+', {"++", "+="}},
            {'-', {"--", "-=", "->"}},
            {'#', {"#label"}}
        };
    private:
        cstring       _source;
        std::uint32_t _state = TOKENIZERSTATE_NONE;
        compile_context & _context;
    public:
        explicit lexer(const cstring& source, compile_context & context);

        /// @brief Tokenize the source into a flat token stream (comments discarded).
        auto tokenize() -> std::vector<language_token>;
    };
}


#endif //CLAW_TOKENIZER_HPP
