//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_HOVER_TEXT_HPP
#define SHADE_HOVER_TEXT_HPP

#include <optional>
#include <string>

#include "../editor_cursor.hpp"
#include "../editor_types.hpp"
#include "../program_analysis.hpp"

namespace shade {
    struct editor_hover {
        /// One declaration on each line.
        std::string text;
        /// The name at the cursor.
        editor_range range;
    };

    /// Shows the declaration of the name at the cursor. See /docs/integrations/lsp.md#hover.
    class hover_text {
        public:
            static std::optional<editor_hover> get(program_analysis &analysis, const editor_cursor &cursor);
    };
} // shade

#endif //SHADE_HOVER_TEXT_HPP
