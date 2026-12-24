//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FUNCTION_DECLARATIONS_HPP
#define SHADE_FUNCTION_DECLARATIONS_HPP

#include <shared/bytecode/function_declaration.hpp>

namespace shade {
    struct function_definition;

    /// How the host sees the functions of a program. See /docs/compiler/code-generation/external-functions.md#in-the-bytecode.
    class function_declarations {
        public:
            [[nodiscard]] static function_declaration create(const function_definition &function);

            /// Whether the host can find the function: not if it is private, in a private module, a method, a lambda or a template.
            [[nodiscard]] static bool is_callable_by_host(const function_definition &function);
    };
} // shade

#endif //SHADE_FUNCTION_DECLARATIONS_HPP
