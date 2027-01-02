//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_TEST_FUNCTIONS_HPP
#define SHADE_TEST_FUNCTIONS_HPP

namespace shade {
    class runtime;

    /// The functions behind the checks of `std::testing`. See /docs/runtime/standard-library/testing.md.
    class test_functions {
        public:
            static void add(runtime &runtime);
    };
} // shade

#endif //SHADE_TEST_FUNCTIONS_HPP
