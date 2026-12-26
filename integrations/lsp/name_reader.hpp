//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_NAME_READER_HPP
#define SHADE_NAME_READER_HPP

#include <cstddef>
#include <optional>
#include <vector>

#include <compiler/frontend/lexer/language_token.hpp>
#include <shared/utils/cstring.hpp>

namespace shade {
    enum class name_part_kind {
        /// The first part: a name, a path, or `this`.
        name,
        /// A field or method of the part before it.
        member,
        /// The part before it is called.
        call,
        index
    };

    /// `get_list()[0].size` consists of a name, a call, an index and a member.
    struct name_part {
        name_part_kind kind = name_part_kind::name;
        /// Empty for a call and an index.
        cstring text = cstring::empty();

        bool operator==(const name_part &) const = default;
    };

    /// Reads a value back from its end, because only the text before the cursor is complete. See /docs/integrations/lsp.md#the-name-at-the-cursor.
    class name_reader {
        public:
            /// The parts of the value that ends with the given token, in the order of the source. Empty if it is something else, such as a calculation between brackets.
            static std::optional<std::vector<name_part>> read(const std::vector<language_token> &tokens, size_t last_token_index);

            /// The opening bracket that belongs to a closing one.
            static std::optional<size_t> find_opening_bracket(const std::vector<language_token> &tokens, size_t closing_token_index);

            static bool is_opening_bracket(const language_token &token);

            static bool is_closing_bracket(const language_token &token);
    };
} // shade

#endif //SHADE_NAME_READER_HPP
