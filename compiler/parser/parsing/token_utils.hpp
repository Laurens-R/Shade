//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_TOKEN_UTILS_HPP
#define SHADE_TOKEN_UTILS_HPP

#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

#include <shared/utils/cstring.hpp>

#include "../../lexer/language_token.hpp"
#include "../scanning/parsed_ranges.hpp"

namespace shade {
    /// A part of the list of tokens. The end is the first token after it, so an empty part is possible.
    struct token_part {
        size_t from_token_index;
        size_t end_token_index;

        [[nodiscard]] bool is_empty() const {
            return from_token_index == end_token_index;
        }
    };

    /// A path as it is written in the source, such as `m::point`.
    struct path_in_source {
        cstring path;
        /// The last token of the path.
        size_t to_token_index;
    };

    enum class bracket_kinds {
        /// `(`, `[` and `{`
        regular,
        /// Also `<`. Only for types: in an expression, `<` can be a comparison.
        including_generics
    };

    class token_utils {
        public:
            /// The positions of a keyword or symbol. The ones between nested brackets are skipped.
            static std::vector<size_t> find_outside_brackets(const std::vector<language_token> &tokens, token_part part, std::string_view spelling, bracket_kinds kinds = bracket_kinds::regular);

            /// The positions of the assignment operators, such as `=`, `:=` and `+=`. The ones between nested brackets are skipped.
            static std::vector<size_t> find_assignments(const std::vector<language_token> &tokens, token_part part, bracket_kinds kinds = bracket_kinds::regular);

            /// Divides the tokens at each separator that is not between nested brackets. There is always at least one part.
            static std::vector<token_part> split_outside_brackets(const std::vector<language_token> &tokens, token_part part, std::string_view separator, bracket_kinds kinds = bracket_kinds::regular);

            /// The number of generic parameters or arguments in a list from `<` to `>`. 0 if there is no list, or if it is empty.
            static size_t count_generics(const std::vector<language_token> &tokens, const std::optional<parsed_range> &list);

            /// Divides the tokens at the positions of the separators, which must be in order. There is always at least one part.
            static std::vector<token_part> split_at(token_part part, const std::vector<size_t> &separator_indexes);

            /// Whether the token is a name that can be given to a definition. Never true for a keyword, or for a literal with the same text.
            static bool is_identifier(const language_token &token);

            /// Whether the token has the text of a number, character or boolean. The kind tells which one it is.
            static bool is_primitive_literal(const language_token &token);

            /// Reads the path that starts at the given token. This is a single token if it is not followed by a `::`.
            static path_in_source read_path(const std::vector<language_token> &tokens, size_t from_token_index, size_t last_token_index);

            /// Whether there is nothing between the two tokens in the source. Both must be symbols.
            static bool are_adjacent_symbols(const language_token &first, const language_token &second);
    };
} // shade

#endif //SHADE_TOKEN_UTILS_HPP
