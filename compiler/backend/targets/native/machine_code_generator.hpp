//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_MACHINE_CODE_GENERATOR_HPP
#define SHADE_MACHINE_CODE_GENERATOR_HPP

#include <memory>
#include <vector>

#include <shared/bytecode/bytecode_program.hpp>

#include "../../external_target.hpp"
#include "../../runtime_function_table.hpp"
#include "machine_program.hpp"

namespace shade {
    /// The entry point of the backend. See /docs/compiler/code-generation/backend.md.
    class machine_code_generator {
        public:
            /// The bytecode must have been checked by the verifier. There must be a target for each external function. The owner is what `function_origin` gives back.
            static std::unique_ptr<machine_program> generate(const bytecode_program &program, const std::vector<external_target> &targets = {}, void *owner = nullptr, const runtime_function_table &runtime_functions = {});
    };
} // shade

#endif //SHADE_MACHINE_CODE_GENERATOR_HPP
