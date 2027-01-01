//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CODE_MEMORY_HPP
#define SHADE_CODE_MEMORY_HPP

#include <cstdint>
#include <deque>
#include <utility>

#include <asmjit/core.h>

#include "vector_constants.hpp"

namespace shade {
    /// The memory that generated code needs as long as it can run. Only the machine layer includes this header.
    struct code_memory {
        asmjit::JitRuntime runtime;
        /// The functions of which the code uses the address, each with that address. The code refers to these elements, and a deque never moves them.
        std::deque<std::pair<asmjit::Label, uint64_t>> function_addresses;
        vector_constants constants;
    };
} // shade

#endif //SHADE_CODE_MEMORY_HPP
