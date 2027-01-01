//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_PREPARATION_HPP
#define SHADE_SIMD_PREPARATION_HPP

namespace shade {
    struct machine_state;

    /// What a program with SIMD types needs from `asmjit`. See /docs/compiler/code-generation/simd.md#two-kinds-of-instructions-on-x64.
    class simd_preparation {
        public:
            /// Must be called once, before the first function.
            static void prepare_compiler(machine_state &state);
            /// Must be called for each function, after `begin_function` added it and before its first operation.
            static void prepare_function(const machine_state &state);
    };
} // shade

#endif //SHADE_SIMD_PREPARATION_HPP
