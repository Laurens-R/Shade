//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_UNALIGNED_COPY_PASS_HPP
#define SHADE_UNALIGNED_COPY_PASS_HPP

#include <asmjit/x86.h>

namespace shade {
    /// Runs after `asmjit` has chosen the registers and the places on the stack. `asmjit` stores and loads a register with an instruction that stops the program if 32 bytes are not at a multiple of 32, and the stack is only aligned to 16. This pass replaces it by the one that accepts every address.
    /// See /docs/compiler/code-generation/simd.md#calls.
    class unaligned_copy_pass : public asmjit::FuncPass {
        public:
            explicit unaligned_copy_pass(asmjit::BaseCompiler &compiler);

            asmjit::Error run_on_function(asmjit::axl::Arena &arena, asmjit::Logger *logger, asmjit::FuncNode *function) override;
    };
} // shade

#endif //SHADE_UNALIGNED_COPY_PASS_HPP
