//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_MACHINE_CONSTANT_HPP
#define SHADE_MACHINE_CONSTANT_HPP

#include <cstdint>

namespace shade {
    /// A fixed integer as the operand of an operation, instead of a register. It has the type of the other operand, and only the bits of that type count. See /docs/compiler/code-generation/machine-layer.md#constants.
    struct machine_constant {
        uint64_t bits = 0;
    };
} // shade

#endif //SHADE_MACHINE_CONSTANT_HPP
