//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_FAR_MEMORY_PASS_HPP
#define SHADE_FAR_MEMORY_PASS_HPP

#include <asmjit/a64.h>

namespace shade {
    /// Runs after `asmjit` has chosen the registers and the places on the stack. A load or store that is too far from the stack pointer for its instruction gets its address from another register.
    /// See /docs/compiler/code-generation/machine-layer.md#large-stack-frames.
    class far_memory_pass : public asmjit::FuncPass {
        private:
            /// The number of bytes that an instruction loads or stores. 0 if it does something else.
            static uint32_t get_access_size(const asmjit::InstNode &instruction);

            asmjit::Error rewrite(asmjit::InstNode &instruction);

        public:
            explicit far_memory_pass(asmjit::BaseCompiler &compiler);

            /// Keeps the registers free that the addresses need. A function without them is not changed.
            static void reserve_registers(asmjit::FuncNode &function);

            asmjit::Error run_on_function(asmjit::axl::Arena &arena, asmjit::Logger *logger, asmjit::FuncNode *function) override;
    };
} // shade

#endif //SHADE_FAR_MEMORY_PASS_HPP
