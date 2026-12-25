//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_LARGE_DEFINITIONS_HPP
#define SHADE_LARGE_DEFINITIONS_HPP

#include <span>
#include <string_view>

namespace shade::benchmarks {
    /// The text of a program with one kind of definition, of which every part uses the one before it. See /docs/compiler/benchmarks.md#large-definitions.
    struct large_definition {
        std::string_view name;
        std::string_view begin;
        std::string_view first_part;
        /// Every part after the first one. `$PREVIOUS` is the number of the part before it, and `$` its own number.
        std::string_view part;
        std::string_view end;
    };

    [[nodiscard]] std::span<const large_definition> get_large_definitions();
} // shade::benchmarks

#endif //SHADE_LARGE_DEFINITIONS_HPP
