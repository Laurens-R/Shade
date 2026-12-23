//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_MACHINE_SIGNATURE_HPP
#define SHADE_MACHINE_SIGNATURE_HPP

#include <vector>

#include "machine_type.hpp"

namespace shade {
    struct machine_signature {
        std::vector<machine_type> parameters{};
        /// At most two. A C function has at most one.
        std::vector<machine_type> results{};
    };
} // shade

#endif //SHADE_MACHINE_SIGNATURE_HPP
