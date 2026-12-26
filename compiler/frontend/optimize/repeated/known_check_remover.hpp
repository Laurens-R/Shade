//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_KNOWN_CHECK_REMOVER_HPP
#define SHADE_KNOWN_CHECK_REMOVER_HPP

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/instruction.hpp>

#include "../register_definitions.hpp"

namespace shade {
    /// Finds the checks that can never fail because of their operands. See /docs/compiler/optimizer.md#4-equal-calculations-and-checks.
    class known_check_remover {
        public:
            /// False for every other instruction.
            [[nodiscard]] static bool can_remove(const bytecode_function &function, const register_definitions &definitions, const instruction &instruction);
    };
} // shade

#endif //SHADE_KNOWN_CHECK_REMOVER_HPP
