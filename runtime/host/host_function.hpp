//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_HOST_FUNCTION_HPP
#define SHADE_HOST_FUNCTION_HPP

#include <compiler/backend/external_target.hpp>
#include <shared/bytecode/function_declaration.hpp>

#include "host_declaration.hpp"

namespace shade {
    /// A function that the host has registered.
    struct host_function {
        host_declaration types{};
        /// The texts for the types. Filled by `load`.
        function_declaration declaration{};
        /// Whether all its types are registered. Known after `load`.
        bool is_complete = false;
        /// The context is the `runtime`.
        host_call call = nullptr;
        /// Whether the program does not have to declare it.
        bool is_optional = false;
    };
} // shade

#endif //SHADE_HOST_FUNCTION_HPP
