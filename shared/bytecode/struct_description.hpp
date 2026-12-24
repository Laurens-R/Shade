//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_STRUCT_DESCRIPTION_HPP
#define SHADE_STRUCT_DESCRIPTION_HPP

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "bytecode_number.hpp"
#include "constructor_description.hpp"
#include "field_description.hpp"

namespace shade {
    /// A struct as the host sees it. See /docs/compiler/code-generation/structs-and-references.md#types-in-the-bytecode.
    struct struct_description {
        /// Such as `geometry::box<i32>`.
        std::string path{};
        size_t size = 0;
        size_t alignment = 1;
        std::vector<field_description> fields{};
        /// The function that does one step of the release. Only if there is something to release.
        std::optional<function_number> step_function{};
        size_t step_count = 0;
        std::vector<constructor_description> constructors{};
        /// The function that writes the zero value to an address, if the struct has one.
        std::optional<function_number> zero_value_function{};

        bool operator==(const struct_description &) const = default;
    };
} // shade

#endif //SHADE_STRUCT_DESCRIPTION_HPP
