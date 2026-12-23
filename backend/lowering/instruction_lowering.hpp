//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_INSTRUCTION_LOWERING_HPP
#define SHADE_INSTRUCTION_LOWERING_HPP

#include <shared/bytecode/instruction.hpp>

#include "lowering_context.hpp"

namespace shade {
    /// Chooses the class for an instruction.
    class instruction_lowering {
        public:
            static void lower(lowering_context &context, const instruction &instruction);
    };
} // shade

#endif //SHADE_INSTRUCTION_LOWERING_HPP
