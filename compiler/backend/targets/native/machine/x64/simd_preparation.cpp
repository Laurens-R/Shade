//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "../simd_preparation.hpp"

#include "../machine_state.hpp"
#include "unaligned_copy_pass.hpp"
#include "upper_half_pass.hpp"

namespace shade {
    void simd_preparation::prepare_compiler(machine_state &state) {
        if (!state.uses_simd) {
            return;
        }

        //`asmjit` stores an error in the state
        static_cast<void>(state.compiler.add_pass<unaligned_copy_pass>());
        static_cast<void>(state.compiler.add_pass<upper_half_pass>());
    }

    void simd_preparation::prepare_function(const machine_state &state) {
        auto *const function = state.compiler.func();

        if (state.uses_simd && function != nullptr) {
            function->frame().set_avx_enabled();
        }
    }
} // shade
