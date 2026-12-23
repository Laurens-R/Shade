//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_SIGNED_DIVISION_HPP
#define SHADE_SIGNED_DIVISION_HPP

#include <asmjit/x86.h>

#include "../machine_type.hpp"

namespace shade {
    struct machine_state;

    /// The signed division of x64, which also works for the smallest number divided by -1. See /docs/compiler/code-generation/machine-layer.md#integers.
    class signed_division {
        private:
            machine_state &p_state;

        public:
            /// Two new registers, which the caller may change.
            struct division_result {
                asmjit::x86::Gp quotient;
                asmjit::x86::Gp remainder;
            };

            explicit signed_division(machine_state &state);

            /// Divides two numbers of the type. An `i8` or `i16` must already be extended to 32 bits. The operands keep their value.
            [[nodiscard]] division_result divide(machine_type type, const asmjit::x86::Gp &dividend, const asmjit::x86::Gp &divisor) const;
    };
} // shade

#endif //SHADE_SIGNED_DIVISION_HPP
