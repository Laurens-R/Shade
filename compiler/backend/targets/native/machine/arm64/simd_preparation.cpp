//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "../simd_preparation.hpp"

#include "../machine_state.hpp"

namespace shade {
    //ARM64 has only one form of each instruction, and its registers have no upper half

    void simd_preparation::prepare_compiler(machine_state &) {
    }

    void simd_preparation::prepare_function(const machine_state &) {
    }
} // shade
