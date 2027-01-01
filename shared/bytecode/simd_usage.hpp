//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_USAGE_HPP
#define SHADE_SIMD_USAGE_HPP

#include <cstddef>

#include "bytecode_function.hpp"
#include "bytecode_program.hpp"

namespace shade {
    /// Finds out where a program uses SIMD. The bytecode must have no errors.
    class simd_usage {
        public:
            static bool uses_simd(const bytecode_function &function);
            static bool uses_simd(const bytecode_program &program);

            /// The room on the stack for all SIMD registers of the function that can contain a value at the same time. See /docs/compiler/code-generation/simd.md#backend.
            static size_t get_stack_size(const bytecode_function &function);
    };
} // shade

#endif //SHADE_SIMD_USAGE_HPP
