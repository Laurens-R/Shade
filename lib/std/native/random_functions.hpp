//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_RANDOM_FUNCTIONS_HPP
#define SHADE_RANDOM_FUNCTIONS_HPP

namespace shade {
    class runtime;

    /// The functions of `std::random`. See /docs/runtime/standard-library/random.md.
    class random_functions {
        public:
            static void add(runtime &runtime);
    };
} // shade

#endif //SHADE_RANDOM_FUNCTIONS_HPP
