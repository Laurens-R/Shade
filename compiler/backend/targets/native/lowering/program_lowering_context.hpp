//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_PROGRAM_LOWERING_CONTEXT_HPP
#define SHADE_PROGRAM_LOWERING_CONTEXT_HPP

#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_program.hpp>

#include "../../../external_target.hpp"
#include "../../../program_memory.hpp"
#include "../call_positions.hpp"
#include "../function_origin.hpp"
#include "../machine/machine_code.hpp"
#include "../machine/machine_function.hpp"
#include "host_call_adapter.hpp"
#include "runtime_call_adapter.hpp"

namespace shade {
    /// What the lowering of all functions of a program shares.
    struct program_lowering_context {
        const bytecode_program &program;
        const program_memory &memory;
        /// With the number of the function as the index.
        const std::vector<machine_function> &functions;
        /// With the number of the external function as the index.
        const std::vector<external_target> &targets;
        /// With the number of the function as the index. The code contains the addresses of these.
        const std::vector<function_origin> &origins;
        machine_code &code;
        call_positions &positions;
        /// The positions of all checks and calls that can fail.
        std::vector<bytecode_position> &failure_positions;
        host_call_adapter &host_calls;
        runtime_call_adapter &runtime_calls;
    };
} // shade

#endif //SHADE_PROGRAM_LOWERING_CONTEXT_HPP
