//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_DECLARATION_TEXT_HPP
#define SHADE_DECLARATION_TEXT_HPP

#include <string>
#include <vector>

#include <compiler/frontend/meta/function_definition.hpp>

#include "definition_finder.hpp"

namespace shade {
    /// Writes a declaration as in the source, without a body and with full paths. See /docs/integrations/lsp.md#hover.
    class declaration_text {
        public:
            static std::string get(const found_definition &definition);

            /// Each parameter as it is in the text of the function.
            static std::vector<std::string> get_parameters(const function_definition &function);
    };
} // shade

#endif //SHADE_DECLARATION_TEXT_HPP
