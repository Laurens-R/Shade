//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "source_text.hpp"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <string>

#include <compiler/frontend/compile_context.hpp>
#include <compiler/frontend/lang/spelling.hpp>
#include <compiler/frontend/lang/symbol_utils.hpp>
#include <compiler/frontend/lexer/lexer.hpp>
#include <compiler/frontend/lexer/token_kind.hpp>
#include <shared/utils/unicode.hpp>

namespace shade {
    namespace {
        constexpr std::string_view byte_order_mark = "\xEF\xBB\xBF";
        /// The first code point that takes two units in UTF-16.
        constexpr char32_t first_long_code_point = 0x10000;
        /// Added at the cursor to see how the lexer reads a name there.
        constexpr char name_mark = 'a';

        std::vector<language_token> read_tokens(const std::string_view text) {
            //the errors are those of the compiler, which has already reported them
            compile_context context;
            std::vector<language_token> tokens;
            lexer lexer(cstring(text), 0, tokens, context);

            while (lexer.read_until_import()) {
            }

            return tokens;
        }

        size_t find_start_of_name(const std::string_view text, size_t offset) {
            while (offset > 0 && symbol_utils::is_identifier_character(text[offset - 1])) {
                --offset;
            }

            return offset;
        }
    }

    source_text::source_text(const cstring &text) : p_text(text) {
        const auto characters = p_text.to_std_string_view();
        p_line_starts.push_back(characters.starts_with(byte_order_mark) ? byte_order_mark.length() : 0);

        for (size_t offset = 0; offset < characters.length(); ++offset) {
            if (characters[offset] == '\n') {
                p_line_starts.push_back(offset + 1);
            }
        }
    }

    std::string_view source_text::get_line(const size_t line) const {
        const size_t start = p_line_starts[line];
        const size_t end = line + 1 < p_line_starts.size() ? p_line_starts[line + 1] - 1 : p_text.length();
        auto characters = p_text.to_std_string_view().substr(start, end - start);

        if (characters.ends_with('\r')) {
            characters.remove_suffix(1);
        }

        return characters;
    }

    size_t source_text::get_offset(const editor_position &position) const {
        if (position.line >= p_line_starts.size()) {
            return p_text.length();
        }

        const auto line = get_line(position.line);
        size_t offset = 0;
        uint32_t unit_count = 0;

        while (offset < line.length() && unit_count < position.character) {
            const auto character = unicode::read_first_character(line.substr(offset));
            offset += character.byte_count;
            unit_count += character.code_point < first_long_code_point ? 1 : 2;
        }

        return p_line_starts[position.line] + offset;
    }

    source_position source_text::get_position_at(const size_t offset) const {
        const auto next_line = std::ranges::upper_bound(p_line_starts, offset);
        const auto line = static_cast<size_t>(std::distance(p_line_starts.begin(), next_line)) - 1;

        return {.line = static_cast<uint32_t>(line + 1), .column = static_cast<uint32_t>(offset - p_line_starts[line] + 1)};
    }

    source_position source_text::get_position(const editor_position &position) const {
        return get_position_at(get_offset(position));
    }

    editor_position source_text::get_editor_position(const source_position &position) const {
        if (position.line == 0) {
            return {};
        }

        if (position.line > p_line_starts.size()) {
            return get_end();
        }

        const auto line = get_line(position.line - 1);
        const size_t end = std::min<size_t>(position.column == 0 ? 0 : position.column - 1, line.length());
        uint32_t unit_count = 0;

        for (size_t offset = 0; offset < end;) {
            const auto character = unicode::read_first_character(line.substr(offset));
            offset += character.byte_count;
            unit_count += character.code_point < first_long_code_point ? 1 : 2;
        }

        return {.line = position.line - 1, .character = unit_count};
    }

    editor_position source_text::get_end() const {
        const size_t last_line = p_line_starts.size() - 1;

        return get_editor_position({.line = static_cast<uint32_t>(last_line + 1), .column = static_cast<uint32_t>(get_line(last_line).length() + 1)});
    }

    editor_range source_text::get_token_range(const source_position &position) const {
        const auto start = get_editor_position(position);

        if (position.line == 0 || position.line > p_line_starts.size() || position.column == 0) {
            return {.start = start, .end = {.line = start.line, .character = start.character + 1}};
        }

        const auto line = get_line(position.line - 1);
        const auto text = line.substr(std::min<size_t>(position.column - 1, line.length()));

        if (text.empty()) {
            return {.start = start, .end = start};
        }

        size_t length = unicode::read_first_character(text).byte_count;

        if (text.starts_with(spelling::modules::keyword_import) && (text.length() == spelling::modules::keyword_import.length() || !symbol_utils::is_identifier_character(text[spelling::modules::keyword_import.length()]))) {
            length = spelling::modules::keyword_import.length();
        } else if (const auto tokens = read_tokens(text); !tokens.empty() && tokens.front().position.column == 1 && (tokens.front().kind == token_kind::name || tokens.front().kind == token_kind::symbol)) {
            length = tokens.front().text.length();
        }

        return {.start = start, .end = get_editor_position({.line = position.line, .column = static_cast<uint32_t>(position.column + length)})};
    }

    std::vector<language_token> source_text::read_name(const editor_position &cursor) const {
        const auto characters = p_text.to_std_string_view();
        size_t end = get_offset(cursor);
        const size_t start = find_start_of_name(characters, end);

        while (end < characters.length() && symbol_utils::is_identifier_character(characters[end])) {
            ++end;
        }

        if (start == end) {
            return {};
        }

        auto tokens = read_tokens(characters.substr(0, end));

        //in a comment or string, the last token is somewhere else or something else
        if (tokens.empty() || tokens.back().kind != token_kind::name || tokens.back().position != get_position_at(start)) {
            return {};
        }

        return tokens;
    }

    std::pair<std::vector<language_token>, bool> source_text::read_before(const editor_position &cursor) const {
        const size_t end = get_offset(cursor);
        const auto characters = p_text.to_std_string_view().substr(0, end);
        auto tokens = read_tokens(std::string(characters) + name_mark);
        const bool can_be_name = !tokens.empty() && tokens.back().kind == token_kind::name && tokens.back().position == get_position_at(find_start_of_name(characters, end));

        if (can_be_name) {
            tokens.pop_back();
        }

        return {std::move(tokens), can_be_name};
    }
} // shade
