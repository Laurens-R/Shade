//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_DOCUMENT_OUTLINE_HPP
#define SHADE_DOCUMENT_OUTLINE_HPP

#include <filesystem>
#include <vector>

#include "../editor_types.hpp"
#include "../program_analysis.hpp"

namespace shade {
    /// Gives all definitions that start in one file as a tree. See /docs/integrations/lsp.md#outline.
    class document_outline {
        public:
            static std::vector<outline_item> get(program_analysis &analysis, const std::filesystem::path &real_path);
    };
} // shade

#endif //SHADE_DOCUMENT_OUTLINE_HPP
