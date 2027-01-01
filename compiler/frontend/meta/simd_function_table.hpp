//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_FUNCTION_TABLE_HPP
#define SHADE_SIMD_FUNCTION_TABLE_HPP

#include <cstddef>
#include <span>
#include <string_view>

#include "simd_function.hpp"
#include "type_definition.hpp"

namespace shade {
    /// The properties of a built-in function for SIMD values.
    struct simd_function_description {
        simd_function function;
        std::string_view keyword;
        /// The number of values between the parentheses. The positions of a `simd_shuffle` count as one of them.
        size_t smallest_value_count;
        size_t largest_value_count;
        /// The elements that the SIMD values can have.
        std::span<const primitive_types> elements;
        /// Whether the type of the result is between `<` and `>`.
        bool needs_type;
        /// Whether the function can be used in a calculation with arrays.
        bool can_use_arrays;
    };

    /// All built-in functions for SIMD values. See /docs/compiler/parser/simd.md#nodes.
    class simd_function_table {
        public:
            /// The function with this keyword, or nullptr if there is none.
            static const simd_function_description *find(std::string_view keyword);

            /// Throws for `none`.
            static const simd_function_description &get(simd_function function);

            static std::span<const simd_function_description> get_functions();
    };
} // shade

#endif //SHADE_SIMD_FUNCTION_TABLE_HPP
