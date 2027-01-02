//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_TEST_FAILURES_HPP
#define SHADE_TEST_FAILURES_HPP

#include <vector>

#include "test_failure.hpp"

namespace shade {
    /// The checks that have failed since the last time that the host asked for them. Each runtime has its own, as data of the host. See /docs/runtime/standard-library/testing.md#in-c.
    class test_failures {
        private:
            bool p_is_running = false;
            std::vector<test_failure> p_failures;

        public:
            /// From now on, the checks can be used. The host does this before the program runs.
            void start();
            [[nodiscard]] bool is_running() const;

            void add(test_failure failure);
            /// Gives the failures, and forgets them.
            [[nodiscard]] std::vector<test_failure> take();
    };
} // shade

#endif //SHADE_TEST_FAILURES_HPP
