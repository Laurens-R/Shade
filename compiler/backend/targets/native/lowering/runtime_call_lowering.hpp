//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_RUNTIME_CALL_LOWERING_HPP
#define SHADE_RUNTIME_CALL_LOWERING_HPP

#include <shared/bytecode/instruction.hpp>

#include "lowering_context.hpp"

namespace shade {
    /// A call to a function of the runtime. The adapter of the function adds the context. The position is the last argument, if the function stores it.
    class runtime_call_lowering {
        public:
            static void lower(lowering_context &context, const instruction &instruction);
    };
} // shade

#endif //SHADE_RUNTIME_CALL_LOWERING_HPP
