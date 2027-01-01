//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_UPPER_HALF_PASS_HPP
#define SHADE_UPPER_HALF_PASS_HPP

#include <asmjit/x86.h>

namespace shade {
    /// Runs after `asmjit` has chosen the registers. The older floating-point instructions, which code of C can use, are slow on many processors while an upper half of a `ymm` register is in use. In a function that uses one, this pass therefore clears them before each call and each return that does not pass a value in one.
    /// See /docs/compiler/code-generation/simd.md#two-kinds-of-instructions-on-x64.
    class upper_half_pass : public asmjit::FuncPass {
        private:
            static bool has_wide_argument(const asmjit::FuncDetail &detail);
            static bool has_wide_result(const asmjit::FuncDetail &detail);
            static bool uses_upper_half(const asmjit::FuncNode &function);

        public:
            explicit upper_half_pass(asmjit::BaseCompiler &compiler);

            asmjit::Error run_on_function(asmjit::axl::Arena &arena, asmjit::Logger *logger, asmjit::FuncNode *function) override;
    };
} // shade

#endif //SHADE_UPPER_HALF_PASS_HPP
