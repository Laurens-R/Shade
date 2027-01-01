//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_HOST_ENUM_HPP
#define SHADE_HOST_ENUM_HPP

#include <cstdint>
#include <optional>
#include <string>
#include <typeindex>

#include "host_type_description.hpp"

namespace shade {
    /// An enum that the host has registered.
    struct host_enum {
        /// Its path in Shade.
        std::string path{};
        std::type_index type;
        host_type_description integer_type{};
        /// Whether the program does not have to contain it.
        bool is_optional = false;
        /// From the program, so empty until `load`.
        std::optional<int64_t> zero_value{};
    };
} // shade

#endif //SHADE_HOST_ENUM_HPP
