//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_CALL_TYPES_HPP
#define SHADE_SIMD_CALL_TYPES_HPP

#include <vector>

#include "type_expression.hpp"

namespace shade {
    /// The types that a built-in function for SIMD values needs and gives.
    struct simd_call_types {
        /// The type that each value must get, in order. Void if it stays as it is.
        std::vector<type_expression> values;
        /// Void if the function gives no value.
        type_expression result;
    };
} // shade

#endif //SHADE_SIMD_CALL_TYPES_HPP
