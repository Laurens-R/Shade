//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_SOURCE_GENERATOR_HPP
#define SHADE_SOURCE_GENERATOR_HPP

#include <cstddef>
#include <string>

namespace shade::benchmarks {
    /// The size of the complete source, see /docs/compiler/benchmarks.md#the-source.
    constexpr size_t complete_source_line_count = 50'000;

    /// Writes valid Shade code for the benchmarks. See /docs/compiler/benchmarks.md#the-source.
    class source_generator {
        public:
            /// Whole modules, until there are at least `line_count` lines.
            [[nodiscard]] static std::string generate_program(size_t line_count);

            /// Functions with 8 loops each, of which `depth` are inside each other. The number of AST nodes does not depend on the depth, which must be 1, 2, 4 or 8.
            [[nodiscard]] static std::string generate_loops(size_t function_count, size_t depth);
    };
} // shade::benchmarks

#endif //SHADE_SOURCE_GENERATOR_HPP
