//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#ifndef SHADE_OPERATION_TYPES_HPP
#define SHADE_OPERATION_TYPES_HPP

#include "type_expression.hpp"

namespace shade {
    /// The types that an operator needs and gives.
    struct operation_types {
        /// The type that the operand must get. Void if it stays as it is, and for the left side of an operator with one operand.
        type_expression left;
        type_expression right;
        type_expression result;
    };
} // shade

#endif //SHADE_OPERATION_TYPES_HPP
