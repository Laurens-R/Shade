//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "hover_text.hpp"

#include "../declaration_text.hpp"
#include "definition_lookup.hpp"

namespace shade {
    std::optional<editor_hover> hover_text::get(program_analysis &analysis, const editor_cursor &cursor) {
        std::string text;

        for (const auto &definition : definition_lookup::find(analysis, cursor)) {
            text += (text.empty() ? "" : "\n") + declaration_text::get(definition);
        }

        if (text.empty()) {
            return std::nullopt;
        }

        return editor_hover{.text = text, .range = cursor.text.get_token_range(cursor.text.read_name(cursor.position).back().position)};
    }
} // shade
