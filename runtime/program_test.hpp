//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_PROGRAM_TEST_HPP
#define SHADE_PROGRAM_TEST_HPP

#include <string>

#include "source_place.hpp"

namespace shade {
    /// A function with `@test` that the host can run. See /docs/runtime/host-interface.md.
    struct program_test {
        std::string path;
        source_place place;

        bool operator==(const program_test &) const = default;
    };
} // shade

#endif //SHADE_PROGRAM_TEST_HPP
