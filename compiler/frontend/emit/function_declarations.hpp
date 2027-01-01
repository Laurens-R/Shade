//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FUNCTION_DECLARATIONS_HPP
#define SHADE_FUNCTION_DECLARATIONS_HPP

#include <string>

#include <shared/bytecode/function_declaration.hpp>

#include "../meta/type_expression.hpp"

namespace shade {
    struct function_definition;

    /// How the host sees the functions of a program. See /docs/compiler/code-generation/external-functions.md#in-the-bytecode.
    class function_declarations {
        private:
            /// Leaves out the `const` of each parameter and result that is a copy, also in a function type. The caller has a copy of its own, so it does not notice that `const`. An alias becomes its original type.
            static void remove_unnoticed_constants(type_expression &type, bool is_passed);

        public:
            /// The type as the host describes it. It is passed if it is that of a parameter or result, and not of a field.
            [[nodiscard]] static std::string get_type_name(type_expression type, bool is_passed);

            /// The name of a function type without the modifiers of a value, such as `func(i32) -> i32`.
            [[nodiscard]] static std::string get_function_type_name(const type_expression &type);

            [[nodiscard]] static function_declaration create(const function_definition &function);

            /// Whether the host can give each parameter and receive the result, which it cannot for a SIMD value.
            [[nodiscard]] static bool has_types_of_host(const function_definition &function);

            /// Whether the host can find the function: not if it is private, in a private module, a method, a lambda or a template.
            [[nodiscard]] static bool is_callable_by_host(const function_definition &function);
    };
} // shade

#endif //SHADE_FUNCTION_DECLARATIONS_HPP
