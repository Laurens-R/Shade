#ifndef SHADE_LEXER_HPP
#define SHADE_LEXER_HPP

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "../../../shared/utils/cstring.hpp"
#include "../compile_context.hpp"
#include "../lang/spelling.hpp"
#include "../meta/source_position.hpp"

#include "language_token.hpp"

namespace shade {
    /// The value of a string literal, and where the literal starts.
    struct text_in_source {
        cstring value;
        source_position position;
    };

    /// Converts the text of one file into tokens, and adds these to a list that all files share. It pauses at each `import`, see /docs/compiler/source-loading.md#the-lexer.
    ///
    /// The rules are defined in docs/language/lexical-structure.md, and the kinds of tokens in docs/compiler/parser/code-map.md#token-kinds.
    /// What the tokens look like:
    ///
    /// - A string literal gives three tokens: `"`, the value with all escape sequences replaced, and `"`.
    /// - A character literal gives one token with the code point of the character as a decimal number.
    /// - A number literal gives one token without the `_` between its digits.
    /// - `<<` and `>>` are not tokens. The parser combines the separate `<` and `>` into a shift operator.
    /// - Comments and whitespace give no tokens.
    ///
    /// Errors are logged in the compile context, after which the lexer continues with the rest of the source.
    class lexer {
        private:
            /// All operators and punctuation, grouped by their first character. Within a group, the longest comes first, so
            /// the first one that matches is the longest one.
            static constexpr auto p_symbols = [] {
                auto symbols = std::to_array<std::string_view>({
                    spelling::scopes::begin_body,
                    spelling::scopes::end_body,
                    spelling::groups::begin_group,
                    spelling::groups::end_group,
                    spelling::groups::group_separator_arguments,
                    spelling::groups::group_separator_directives,
                    spelling::types::array_index_begin,
                    spelling::types::array_index_end,
                    spelling::types::dynamic_array,
                    spelling::modules::module_separator,
                    spelling::functions::func_return_type,
                    spelling::functions::variable_arguments,
                    spelling::structs::member_access,
                    spelling::attributes::attr_indicator,
                    spelling::variables::assignment,
                    spelling::variables::reference_assignment,
                    spelling::variables::move_assignment,
                    spelling::operators::operator_add,
                    spelling::operators::operator_sub,
                    spelling::operators::operator_mul,
                    spelling::operators::operator_div,
                    spelling::operators::operator_mod,
                    spelling::operators::operator_bitwise_and,
                    spelling::operators::operator_bitwise_or,
                    spelling::operators::operator_bitwise_xor,
                    spelling::operators::operator_bitwise_not,
                    spelling::operators::operator_increment,
                    spelling::operators::operator_decrement,
                    spelling::operators::operator_add_assign,
                    spelling::operators::operator_sub_assign,
                    spelling::operators::operator_mul_assign,
                    spelling::operators::operator_div_assign,
                    spelling::operators::operator_mod_assign,
                    spelling::operators::operator_bitwise_and_assign,
                    spelling::operators::operator_bitwise_or_assign,
                    spelling::operators::operator_bitwise_xor_assign,
                    spelling::operators::operator_lshift_assign,
                    spelling::operators::operator_rshift_assign,
                    spelling::comparisons::comparison_equal,
                    spelling::comparisons::comparison_not_equal,
                    spelling::comparisons::comparison_reference_equal,
                    spelling::comparisons::comparison_reference_not_equal,
                    spelling::comparisons::comparison_greater,
                    spelling::comparisons::comparison_less,
                    spelling::comparisons::comparison_greater_equal,
                    spelling::comparisons::comparison_less_equal,
                    spelling::logic::logic_not,
                    spelling::logic::logic_and,
                    spelling::logic::logic_or,
                    spelling::conditional::inline_conditional_symbol,
                    spelling::conditional::inline_if_else_symbol
                });

                std::ranges::sort(symbols, [](const std::string_view left, const std::string_view right) {
                    return left[0] != right[0] ? left[0] < right[0] : left.length() > right.length();
                });

                return symbols;
            }();

            static constexpr size_t p_ascii_character_count = 128;

            /// For each ASCII character, the index in p_symbols of the first symbol that starts with it or with a later
            /// character. The symbols of a character therefore end where those of the next one begin.
            static constexpr auto p_symbol_group_indices = [] {
                std::array<size_t, p_ascii_character_count + 1> indices{};

                for (size_t character = 0; character < indices.size(); ++character) {
                    indices[character] = static_cast<size_t>(std::ranges::count_if(p_symbols, [&](const std::string_view symbol) {
                        return static_cast<size_t>(symbol[0]) < character;
                    }));
                }

                return indices;
            }();

            cstring p_source;
            compile_context &p_context;
            std::vector<language_token> &p_tokens;
            size_t p_index = 0;
            source_position p_position{.line = 1, .column = 1};

            /// The source that has not been read yet.
            [[nodiscard]] auto get_remaining_source() const -> std::string_view;

            /// The character at `offset` from the current position, or the null character past the end.
            [[nodiscard]] auto peek_character(size_t offset = 0) const -> char;

            /// Whether the remaining source starts with `text`.
            [[nodiscard]] auto is_next(std::string_view text) const -> bool;

            [[nodiscard]] auto is_at_end() const -> bool;

            /// Whether a line ends here, with a line feed or with a carriage return and a line feed.
            [[nodiscard]] auto is_at_newline() const -> bool;

            /// Move past `count` bytes, and keep track of the line and the column.
            auto advance(size_t count = 1) -> void;

            auto skip_line_comment() -> void;

            auto skip_block_comment() -> void;

            /// Skip all whitespace and comments up to the next token.
            auto skip_separators() -> void;

            /// Read an identifier, a keyword, or any other word that starts with a letter or `_`. Returns false for the keyword `import`, which gives no token.
            auto read_word() -> bool;

            auto read_number() -> void;

            auto read_string() -> void;

            /// Read the characters of a string, up to the closing quote or the end of the source.
            auto read_string_value() -> cstring;

            auto read_character() -> void;

            auto read_compiler_directive() -> void;

            /// Read the longest operator or punctuation token. Returns false if there is none at the current position.
            auto read_symbol() -> bool;

            /// Read one character or escape sequence of a string or character literal, and return its code point. Empty if it
            /// is invalid. The error has then been logged.
            auto read_literal_character() -> std::optional<char32_t>;

            auto read_escape_sequence() -> std::optional<char32_t>;

            auto skip_invalid_character() -> void;

        public:
            /// Everything that is read belongs to the given part, until `set_part` is called.
            lexer(const cstring &source, uint32_t part, std::vector<language_token> &tokens, compile_context &context);

            auto set_part(uint32_t part) -> void;

            /// Add the tokens up to the next keyword `import`, and return the position of that keyword. Empty at the end of the source.
            auto read_until_import() -> std::optional<source_position>;

            /// Read a string literal without adding tokens. Empty if there is none at the current position, or if it is never closed.
            auto read_text() -> std::optional<text_in_source>;

            /// Read a `;` without adding a token. Returns false if there is none at the current position.
            auto read_end_of_statement() -> bool;
    };
} // shade

#endif //SHADE_LEXER_HPP
