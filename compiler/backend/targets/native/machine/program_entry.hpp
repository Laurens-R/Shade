//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_PROGRAM_ENTRY_HPP
#define SHADE_PROGRAM_ENTRY_HPP

namespace shade {
    struct machine_state;

    /// The code that C++ and generated code use to enter and leave a program. See /docs/compiler/code-generation/machine-layer.md#entering-and-leaving.
    class program_entry {
        public:
            /// Adds `enter` and `leave` to the code.
            static void generate(machine_state &state);
    };
} // shade

#endif //SHADE_PROGRAM_ENTRY_HPP
