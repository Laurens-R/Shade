//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_TIME_FUNCTIONS_HPP
#define SHADE_TIME_FUNCTIONS_HPP

namespace shade {
    class runtime;

    /// The functions and types of `std::time`. See /docs/runtime/standard-library/time.md.
    class time_functions {
        public:
            static void add(runtime &runtime);
    };
} // shade

#endif //SHADE_TIME_FUNCTIONS_HPP
