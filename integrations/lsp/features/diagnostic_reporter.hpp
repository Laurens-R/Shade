//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_DIAGNOSTIC_REPORTER_HPP
#define SHADE_DIAGNOSTIC_REPORTER_HPP

#include <filesystem>
#include <memory>
#include <set>
#include <vector>

#include "../editor_types.hpp"
#include "../program_analysis.hpp"

namespace shade {
    /// Decides what the editor must show for each file, and remembers which files have something to remove. See /docs/integrations/lsp.md#errors-in-the-editor.
    class diagnostic_reporter {
        private:
            std::set<std::filesystem::path> p_files_with_diagnostics;

        public:
            /// Joins the errors and warnings of all programs. A file that had them before and has none now gets an empty list.
            std::vector<file_diagnostics> update(const std::vector<std::shared_ptr<program_analysis>> &analyses);
    };
} // shade

#endif //SHADE_DIAGNOSTIC_REPORTER_HPP
