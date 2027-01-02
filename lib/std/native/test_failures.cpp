//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "test_failures.hpp"

#include <utility>

namespace shade {
    void test_failures::start() {
        p_is_running = true;
    }

    bool test_failures::is_running() const {
        return p_is_running;
    }

    void test_failures::add(test_failure failure) {
        p_failures.push_back(std::move(failure));
    }

    std::vector<test_failure> test_failures::take() {
        return std::exchange(p_failures, {});
    }
} // shade
