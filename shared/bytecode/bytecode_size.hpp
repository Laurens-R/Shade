//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_BYTECODE_SIZE_HPP
#define SHADE_BYTECODE_SIZE_HPP

#include <cstddef>

#include "bytecode_function.hpp"
#include "bytecode_program.hpp"

namespace shade {
    /// Counts instructions, operands and stack slots, for the limits in /docs/compiler/code-generation/limits.md. The bytecode must have no errors.
    class bytecode_size {
        public:
            static size_t get_size(const bytecode_function &function);
            /// The size of one of the blocks of the function.
            static size_t get_size(const bytecode_function &function, const bytecode_block &block);
            /// What the function counts for in the size of its program, which is more than its own size.
            static size_t get_size_in_program(const bytecode_function &function);
            static size_t get_size(const bytecode_program &program);
            /// The room that the stack slots of the function need, with their alignment, and its SIMD registers. If that is more than `maximum_slots_size`, the result is only certain to be larger than that limit.
            static size_t get_stack_size(const bytecode_function &function);
    };
} // shade

#endif //SHADE_BYTECODE_SIZE_HPP
