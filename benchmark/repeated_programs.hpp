//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_REPEATED_PROGRAMS_HPP
#define SHADE_REPEATED_PROGRAMS_HPP

#include <array>
#include <string_view>

namespace shade::benchmarks {
    /// A program that spends all of its time in a loop, so that it shows how fast the generated code is. It has no output.
    struct repeated_program {
        std::string_view name;
        std::string_view source;
    };

    extern const std::array<repeated_program, 10> repeated_programs;
} // shade::benchmarks

#endif //SHADE_REPEATED_PROGRAMS_HPP
