//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_DEFINITION_LOOKUP_HPP
#define SHADE_DEFINITION_LOOKUP_HPP

#include <vector>

#include "../definition_finder.hpp"
#include "../editor_cursor.hpp"
#include "../editor_types.hpp"
#include "../program_analysis.hpp"

namespace shade {
    /// Answers what the name at the cursor refers to. See /docs/integrations/lsp.md#go-to-definition.
    class definition_lookup {
        public:
            static std::vector<found_definition> find(program_analysis &analysis, const editor_cursor &cursor);

            /// The names of the definitions. Something that is not in the source has no place.
            static std::vector<file_range> find_places(program_analysis &analysis, const editor_cursor &cursor);
    };
} // shade

#endif //SHADE_DEFINITION_LOOKUP_HPP
