//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_ENUM_DESCRIPTION_HPP
#define SHADE_ENUM_DESCRIPTION_HPP

#include <cstdint>
#include <string>

namespace shade {
    /// An enum as the host sees it. See /docs/compiler/code-generation/structs-and-references.md#types-in-the-bytecode.
    struct enum_description {
        std::string path{};
        /// The integer type of its values, such as `i32`.
        std::string integer_type{};
        /// The value of its first name, which is not always 0.
        int64_t zero_value = 0;

        bool operator==(const enum_description &) const = default;
    };
} // shade

#endif //SHADE_ENUM_DESCRIPTION_HPP
