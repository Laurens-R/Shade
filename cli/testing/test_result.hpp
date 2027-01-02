//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_TEST_RESULT_HPP
#define SHADE_TEST_RESULT_HPP

#include <chrono>
#include <string>
#include <vector>

#include <lib/std/native/test_failure.hpp>
#include <runtime/source_place.hpp>

namespace shade {
    /// How a test ended. It passed if there are no failures.
    struct test_result {
        std::string path;
        /// Where the test is declared.
        source_place place;
        std::vector<test_failure> failures;
        std::chrono::milliseconds time{};
    };
} // shade

#endif //SHADE_TEST_RESULT_HPP
