//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_MACHINE_REGISTER_HPP
#define SHADE_MACHINE_REGISTER_HPP

#include <cstdint>

#include "machine_type.hpp"

namespace shade {
    /// A virtual register. Only the bits of its type are defined. The real register can contain anything above them.
    struct machine_register {
        uint32_t number = 0;
        machine_type type = machine_type::i64;

        bool operator==(const machine_register &) const = default;
    };
} // shade

#endif //SHADE_MACHINE_REGISTER_HPP
