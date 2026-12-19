//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_FUNCTION_TYPE_HPP
#define SHADE_FUNCTION_TYPE_HPP

#include <vector>

#include "type_expression.hpp"

namespace shade {
    /// The type of a function that is used as a value, such as `func(i32) -> bool`.
    struct function_type {
        std::vector<type_expression> parameter_types;
        /// Void if the function does not return a value.
        type_expression return_type;
    };
} // shade

#endif //SHADE_FUNCTION_TYPE_HPP
