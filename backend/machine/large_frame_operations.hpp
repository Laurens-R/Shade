//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_LARGE_FRAME_OPERATIONS_HPP
#define SHADE_LARGE_FRAME_OPERATIONS_HPP

namespace shade {
    struct machine_state;

    /// Makes functions possible that use more of the stack than one instruction can reach. See /docs/compiler/code-generation/machine-layer.md#large-stack-frames.
    class large_frame_operations {
        public:
            /// Must be called once, before the first function.
            static void prepare_compiler(machine_state &state);
            /// Must be called for each function, after its last operation and before `asmjit` ends it.
            static void prepare_function(machine_state &state);
    };
} // shade

#endif //SHADE_LARGE_FRAME_OPERATIONS_HPP
