//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_EDITOR_CURSOR_HPP
#define SHADE_EDITOR_CURSOR_HPP

#include <filesystem>

#include "editor_types.hpp"
#include "source_text.hpp"

namespace shade {
    /// Where the user asks for something. The text is that of the editor, also if an older analysis is used.
    struct editor_cursor {
        std::filesystem::path path;
        const source_text &text;
        editor_position position;
    };
} // shade

#endif //SHADE_EDITOR_CURSOR_HPP
