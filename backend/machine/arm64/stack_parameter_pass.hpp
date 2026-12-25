//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_STACK_PARAMETER_PASS_HPP
#define SHADE_STACK_PARAMETER_PASS_HPP

#include <asmjit/a64.h>

namespace shade {
    /// Runs after `asmjit` has chosen the registers and the places on the stack. In a function that keeps the frame pointer, `asmjit` reads a parameter that stays on the stack at a distance from the frame pointer that is only right for x64. This pass corrects it.
    class stack_parameter_pass : public asmjit::FuncPass {
        private:
            static constexpr const char *p_name = "stack_parameter_pass";

        public:
            explicit stack_parameter_pass(asmjit::BaseCompiler &compiler);

            /// Adds the pass, if the compiler does not have it yet. A function without a frame pointer is not changed.
            [[nodiscard]] static asmjit::Error prepare_compiler(asmjit::BaseCompiler &compiler);

            asmjit::Error run_on_function(asmjit::axl::Arena &arena, asmjit::Logger *logger, asmjit::FuncNode *function) override;
    };
} // shade

#endif //SHADE_STACK_PARAMETER_PASS_HPP
