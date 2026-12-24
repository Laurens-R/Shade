//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FIELD_DESCRIPTION_HPP
#define SHADE_FIELD_DESCRIPTION_HPP

#include <cstddef>
#include <string>

namespace shade {
    struct field_description {
        std::string name{};
        /// As in the source, such as `const ref point`.
        std::string type{};
        size_t offset = 0;

        bool operator==(const field_description &) const = default;
    };
} // shade

#endif //SHADE_FIELD_DESCRIPTION_HPP
