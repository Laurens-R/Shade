//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_CHOSEN_FUNCTION_HPP
#define SHADE_CHOSEN_FUNCTION_HPP

#include <optional>
#include <vector>

#include "type_expression.hpp"

namespace shade {
    struct function_definition;

    /// The function that a call refers to.
    struct chosen_function {
        function_definition *function;
        /// In the order of the generic parameters of the function itself. Not set if they depend on a generic parameter of the code around the call.
        std::optional<std::vector<type_expression>> generic_arguments;
    };
} // shade

#endif //SHADE_CHOSEN_FUNCTION_HPP
