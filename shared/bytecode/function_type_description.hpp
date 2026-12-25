//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_FUNCTION_TYPE_DESCRIPTION_HPP
#define SHADE_FUNCTION_TYPE_DESCRIPTION_HPP

#include <string>

#include "bytecode_number.hpp"

namespace shade {
    /// A function type that the host can use, so that it can also make a value of it. See /docs/compiler/code-generation/functions-as-values.md#values-that-the-host-makes.
    struct function_type_description {
        /// Without the modifiers of a value, such as `func(i32) -> i32`. The types in it are written as in a `function_declaration`.
        std::string name{};
        /// The function that calls a value of the host.
        function_number function{};

        bool operator==(const function_type_description &) const = default;
    };
} // shade

#endif //SHADE_FUNCTION_TYPE_DESCRIPTION_HPP
