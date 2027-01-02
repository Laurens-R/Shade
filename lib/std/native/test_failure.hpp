//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_TEST_FAILURE_HPP
#define SHADE_TEST_FAILURE_HPP

#include <string>

#include <runtime/source_place.hpp>

namespace shade {
    /// Something that is wrong according to a test.
    struct test_failure {
        source_place place;
        std::string text;

        bool operator==(const test_failure &) const = default;
    };
} // shade

#endif //SHADE_TEST_FAILURE_HPP
