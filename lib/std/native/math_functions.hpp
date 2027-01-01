//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_MATH_FUNCTIONS_HPP
#define SHADE_MATH_FUNCTIONS_HPP

namespace shade {
    class runtime;

    /// The functions of `std::math` that are not written in Shade. See /docs/runtime/standard-library/math.md.
    class math_functions {
        public:
            static void add(runtime &runtime);
    };
} // shade

#endif //SHADE_MATH_FUNCTIONS_HPP
