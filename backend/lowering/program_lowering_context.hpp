//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_PROGRAM_LOWERING_CONTEXT_HPP
#define SHADE_PROGRAM_LOWERING_CONTEXT_HPP

#include <vector>

#include <shared/bytecode/bytecode_program.hpp>

#include "../call_positions.hpp"
#include "../machine/machine_code.hpp"
#include "../machine/machine_function.hpp"
#include "../program_memory.hpp"

namespace shade {
    /// What the lowering of all functions of a program shares.
    struct program_lowering_context {
        const bytecode_program &program;
        const program_memory &memory;
        /// With the number of the function as the index.
        const std::vector<machine_function> &functions;
        machine_code &code;
        call_positions &positions;
    };
} // shade

#endif //SHADE_PROGRAM_LOWERING_CONTEXT_HPP
