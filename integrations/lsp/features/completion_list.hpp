//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_COMPLETION_LIST_HPP
#define SHADE_COMPLETION_LIST_HPP

#include <vector>

#include "../editor_cursor.hpp"
#include "../editor_types.hpp"
#include "../program_analysis.hpp"

namespace shade {
    /// Gives everything that can be written at the cursor. See /docs/integrations/lsp.md#completion.
    class completion_list {
        public:
            static std::vector<completion_item> get(program_analysis &analysis, const editor_cursor &cursor);
    };
} // shade

#endif //SHADE_COMPLETION_LIST_HPP
