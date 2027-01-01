//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_HOST_STRUCT_HPP
#define SHADE_HOST_STRUCT_HPP

#include <cstddef>
#include <optional>
#include <string>
#include <typeindex>
#include <vector>

#include <shared/bytecode/struct_description.hpp>

#include "host_type_description.hpp"

namespace shade {
    struct host_field {
        std::string name{};
        host_type_description type{};
        size_t offset = 0;
    };

    /// A struct that the host has registered.
    struct host_struct {
        /// Its path in Shade.
        std::string path{};
        std::type_index type;
        size_t size = 0;
        size_t alignment = 1;
        std::vector<host_field> fields{};
        /// Whether the program does not have to contain it.
        bool is_optional = false;
        /// The struct of the program. Empty until `load`, or if the program does not have it.
        std::optional<struct_description> program{};
    };
} // shade

#endif //SHADE_HOST_STRUCT_HPP
