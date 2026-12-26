//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_EXTERNAL_DECLARATION_HPP
#define SHADE_EXTERNAL_DECLARATION_HPP

#include <vector>

#include "../../../compile_context.hpp"
#include "../../../lexer/language_token.hpp"
#include "../../../meta/function_definition.hpp"
#include "../../scanning/parsed_ranges.hpp"

#include "attribute_context.hpp"

namespace shade {
    /// The rules for external functions that do not depend on which attribute makes them external. See /docs/compiler/parser/attributes.md#external-functions.
    class external_declaration {
        private:
            /// The first attribute that tells where the function is implemented. Returns nullptr if there is none.
            static const attribute_instance *find_external_attribute(const function_definition &function);

        public:
            /// Checks what every external function needs. Returns false after logging an error.
            static bool check(const attribute_context &context);

            /// Reports a function in a module that has no body, and no attribute that tells where it is implemented.
            static void check_missing_body(const std::vector<language_token> &tokens, const parsed_ranges &ranges, const function_definition &function, compile_context &context);

            /// Whether the function has the attribute for a C library, also if it is wrong or if the function has a body.
            [[nodiscard]] static bool has_c_attribute(const function_definition &function);
    };
} // shade

#endif //SHADE_EXTERNAL_DECLARATION_HPP
