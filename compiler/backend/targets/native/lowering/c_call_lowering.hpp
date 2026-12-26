//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_C_CALL_LOWERING_HPP
#define SHADE_C_CALL_LOWERING_HPP

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/instruction.hpp>

#include "../../../external_target.hpp"
#include "../machine/c_call_signature.hpp"
#include "lowering_context.hpp"

namespace shade {
    /// A direct call to a C function. See /docs/compiler/code-generation/external-functions.md#calling-a-c-function.
    class c_call_lowering {
        public:
            /// How C is called by the instruction, with the variable arguments of that call.
            [[nodiscard]] static c_call_signature create_signature(const bytecode_program &program, const bytecode_function &function, const instruction &instruction);
            static void lower(lowering_context &context, const instruction &instruction, const c_target &target);
    };
} // shade

#endif //SHADE_C_CALL_LOWERING_HPP
