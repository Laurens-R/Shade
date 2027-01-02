//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_HASHING_FUNCTIONS_HPP
#define SHADE_HASHING_FUNCTIONS_HPP

namespace shade {
    class runtime;

    /// The functions of `std::hashing`. See /docs/runtime/standard-library/hashing.md.
    class hashing_functions {
        public:
            static void add(runtime &runtime);
    };
} // shade

#endif //SHADE_HASHING_FUNCTIONS_HPP
