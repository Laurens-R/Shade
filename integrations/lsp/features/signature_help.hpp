//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_SIGNATURE_HELP_HPP
#define SHADE_SIGNATURE_HELP_HPP

#include <optional>

#include "../editor_cursor.hpp"
#include "../editor_types.hpp"
#include "../program_analysis.hpp"

namespace shade {
    /// Shows the parameters of the function that is being called. See /docs/integrations/lsp.md#signature-help.
    class signature_help {
        public:
            static std::optional<signature_list> get(program_analysis &analysis, const editor_cursor &cursor);
    };
} // shade

#endif //SHADE_SIGNATURE_HELP_HPP
