//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CALLABLE_FUNCTION_HPP
#define SHADE_CALLABLE_FUNCTION_HPP

#include "bytecode_number.hpp"
#include "function_declaration.hpp"

namespace shade {
    /// A function that the host can find and call.
    struct callable_function {
        function_declaration declaration{};
        function_number function{};

        bool operator==(const callable_function &) const = default;
    };
} // shade

#endif //SHADE_CALLABLE_FUNCTION_HPP
