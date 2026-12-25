//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_X64_CONSTANT_OPERAND_HPP
#define SHADE_X64_CONSTANT_OPERAND_HPP

#include <asmjit/core.h>

#include "../machine_constant.hpp"
#include "../machine_type.hpp"

namespace shade {
    struct machine_state;

    /// Makes a constant that an instruction of x64 can use as its last operand.
    class constant_operand {
        public:
            /// The constant itself if it fits in an `add`, `sub` or `cmp`, and a new register with its value otherwise.
            [[nodiscard]] static asmjit::Operand create(machine_state &state, machine_type type, machine_constant constant);
    };
} // shade

#endif //SHADE_X64_CONSTANT_OPERAND_HPP
