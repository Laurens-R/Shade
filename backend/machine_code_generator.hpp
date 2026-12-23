//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_MACHINE_CODE_GENERATOR_HPP
#define SHADE_MACHINE_CODE_GENERATOR_HPP

#include <memory>

#include <shared/bytecode/bytecode_program.hpp>

#include "machine_program.hpp"

namespace shade {
    /// The entry point of the backend. See /docs/compiler/code-generation/backend.md.
    class machine_code_generator {
        public:
            /// The bytecode must have been checked by the verifier.
            static std::unique_ptr<machine_program> generate(const bytecode_program &program);
    };
} // shade

#endif //SHADE_MACHINE_CODE_GENERATOR_HPP
