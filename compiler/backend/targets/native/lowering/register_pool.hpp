//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_REGISTER_POOL_HPP
#define SHADE_REGISTER_POOL_HPP

#include <array>
#include <cstddef>
#include <vector>

#include "../machine/machine_code.hpp"
#include "../machine/machine_register.hpp"
#include "../machine/machine_type.hpp"

namespace shade {
    /// The registers of a function that contain no value anymore. `asmjit` takes more time for each register, so a new value first gets one of these. See /docs/compiler/code-generation/backend.md#using-a-register-again.
    class register_pool {
        private:
            /// For each type.
            std::array<std::vector<machine_register>, machine_type_count> p_registers;

        public:
            /// A register for a value that is only used in the current block.
            [[nodiscard]] machine_register take(const machine_code &code, machine_type type);

            /// The value in the register is not used anymore.
            void give_back(machine_register value);
    };
} // shade

#endif //SHADE_REGISTER_POOL_HPP
