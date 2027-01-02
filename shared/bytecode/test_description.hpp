//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_TEST_DESCRIPTION_HPP
#define SHADE_TEST_DESCRIPTION_HPP

#include <string>

#include "bytecode_function.hpp"
#include "bytecode_number.hpp"

namespace shade {
    /// A function with `@test` that the command can run. See /docs/runtime/testing.md#a-test-build.
    struct test_description {
        std::string path;
        function_number function{};
        /// Where the function is declared.
        bytecode_position position{};

        bool operator==(const test_description &) const = default;
    };
} // shade

#endif //SHADE_TEST_DESCRIPTION_HPP
