//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_QUOTED_TEXT_HPP
#define SHADE_QUOTED_TEXT_HPP

#include <string>
#include <string_view>

namespace shade {
    /// The text between quotation marks on a single line, as a string literal in the source. See /docs/language/lexical-structure.md#escape-sequences.
    std::string get_quoted_text(std::string_view text);
} // shade

#endif //SHADE_QUOTED_TEXT_HPP
