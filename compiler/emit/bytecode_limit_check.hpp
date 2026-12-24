//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_BYTECODE_LIMIT_CHECK_HPP
#define SHADE_BYTECODE_LIMIT_CHECK_HPP

#include <shared/bytecode/bytecode_program.hpp>

namespace shade {
    class compile_context;

    /// Logs an error for each function that is too large, and for a program that is too large. See /docs/compiler/code-generation/limits.md.
    class bytecode_limit_check {
        public:
            /// The bytecode must have been emitted from the program in the context.
            static void check(compile_context &context, const bytecode_program &program);
    };
} // shade

#endif //SHADE_BYTECODE_LIMIT_CHECK_HPP
