//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_RULES_HPP
#define SHADE_SIMD_RULES_HPP

#include "../lang/ops_and_actions.hpp"

#include "simd_type.hpp"
#include "type_definition.hpp"

namespace shade {
    /// The tables with the type rules for SIMD values. Only `type_checker` uses them. See /docs/compiler/parser/simd.md#type-rules.
    class simd_rules {
        public:
            /// Whether an operator exists for a SIMD value with these elements. `negate` is the `-` before an operand.
            static bool has_operator(ops_and_actions operation, primitive_types element);

            /// Whether the operator compares, so that its result is a mask.
            static bool is_comparison(ops_and_actions operation);

            /// Whether the operator calculates with the values themselves, so that it can be used for each element of an array. Not for `&&`, `!` and a comparison of addresses.
            static bool is_calculation(ops_and_actions operation);

            /// The type of a mask for values of this type: unsigned integers of the same width.
            static simd_type get_mask(const simd_type &type);

            /// Whether each number can be converted from the one type to the other, as in `simd128<f32>(v)`.
            static bool can_convert(const simd_type &from, const simd_type &target);
    };
} // shade

#endif //SHADE_SIMD_RULES_HPP
