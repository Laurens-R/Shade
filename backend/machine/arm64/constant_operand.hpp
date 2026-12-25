//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_ARM64_CONSTANT_OPERAND_HPP
#define SHADE_ARM64_CONSTANT_OPERAND_HPP

#include <asmjit/core.h>

#include "../machine_constant.hpp"
#include "../machine_type.hpp"

namespace shade {
    struct machine_state;

    /// Makes a constant that an instruction of ARM64 can use as its last operand.
    class constant_operand {
        public:
            /// The constant itself if it fits in an `add`, `sub` or `cmp`, and a new register with its value otherwise. The bits above a small type are filled with its sign or with zeros.
            [[nodiscard]] static asmjit::Operand create(machine_state &state, machine_type type, machine_constant constant, bool is_signed);
    };
} // shade

#endif //SHADE_ARM64_CONSTANT_OPERAND_HPP
