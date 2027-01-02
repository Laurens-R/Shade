//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_DECLARED_TYPE_HPP
#define SHADE_DECLARED_TYPE_HPP

#include <optional>
#include <string_view>

#include "function_declaration.hpp"

namespace shade {
    /// What the name of a type says about the value itself, without what an address refers to.
    struct declared_value {
        std::string_view name;
        bool is_reference = false;
        bool is_pointer = false;
        bool is_fixed_array = false;
        bool is_function = false;
    };

    /// Reads the names of types in the bytecode, such as `const ref point[]` in a `function_declaration` or a `field_description`. See /docs/compiler/code-generation/external-functions.md#in-the-bytecode.
    class declared_type {
        private:
            static bool remove_text(std::string_view &type, std::string_view text);
            /// Removes the keyword with the space after it.
            static bool remove_modifier(std::string_view &type, std::string_view keyword);
            /// Whether the name is that of a function value, and not of an array of them.
            static bool is_function(std::string_view type);

        public:
            [[nodiscard]] static declared_value describe(std::string_view type);

            /// The types in the name of a function type, such as `func(i32) -> i32`. Empty if it is another type.
            [[nodiscard]] static std::optional<function_declaration> split_function(std::string_view type);

            /// The name that is left without all modifiers and arrays: that of a struct, enum or number, or a function type such as `func(i32) -> i32`.
            [[nodiscard]] static std::string_view get_innermost_name(std::string_view type);
    };
} // shade

#endif //SHADE_DECLARED_TYPE_HPP
