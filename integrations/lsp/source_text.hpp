//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_SOURCE_TEXT_HPP
#define SHADE_SOURCE_TEXT_HPP

#include <cstddef>
#include <string_view>
#include <utility>
#include <vector>

#include <compiler/frontend/lexer/language_token.hpp>
#include <compiler/frontend/meta/source_position.hpp>
#include <shared/utils/cstring.hpp>

#include "editor_types.hpp"

namespace shade {
    /// The text of one file. Converts between the places of the editor and those of the compiler, and finds what is at a place. The part of a `source_position` is not known here, so it is always 0. See /docs/integrations/lsp.md#files-and-positions.
    class source_text {
        private:
            cstring p_text;
            /// Where each line starts. The byte order mark does not belong to the first line, just as in the lexer.
            std::vector<size_t> p_line_starts;

            /// Without the characters that end it.
            [[nodiscard]] std::string_view get_line(size_t line) const;

            /// The place in the text. A place outside the text gives the nearest one.
            [[nodiscard]] size_t get_offset(const editor_position &position) const;

            [[nodiscard]] source_position get_position_at(size_t offset) const;

        public:
            explicit source_text(const cstring &text);

            [[nodiscard]] source_position get_position(const editor_position &position) const;

            [[nodiscard]] editor_position get_editor_position(const source_position &position) const;

            /// The end of the last line.
            [[nodiscard]] editor_position get_end() const;

            /// The range of the name or symbol that starts there, or otherwise of one character.
            [[nodiscard]] editor_range get_token_range(const source_position &position) const;

            /// The tokens up to and including the name at the cursor. Empty if there is no name, such as in a comment or string.
            [[nodiscard]] std::vector<language_token> read_name(const editor_position &cursor) const;

            /// The tokens before the cursor, without the name that is being typed. Its last token is therefore what comes before that name.
            /// The second value tells whether there can be a name at the cursor, so it is false in a comment, string or number.
            [[nodiscard]] std::pair<std::vector<language_token>, bool> read_before(const editor_position &cursor) const;
    };
} // shade

#endif //SHADE_SOURCE_TEXT_HPP
