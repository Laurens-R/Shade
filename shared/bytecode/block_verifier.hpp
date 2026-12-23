//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_BLOCK_VERIFIER_HPP
#define SHADE_BLOCK_VERIFIER_HPP

#include <optional>
#include <string>

#include "bytecode_block.hpp"
#include "bytecode_function.hpp"
#include "bytecode_number.hpp"
#include "instruction.hpp"
#include "verification_error.hpp"

namespace shade {
    /// Checks the structure of the blocks of a function, and the targets of their instructions. See /docs/compiler/code-generation/bytecode.md#verification.
    class block_verifier {
        private:
            static std::optional<std::string> check_signature(const bytecode_function &function);
            static std::optional<verification_error> check_parameters(const bytecode_function &function);
            static std::optional<verification_error> check_end(const bytecode_function &function, block_number block);
            static std::optional<std::string> check_targets(const bytecode_function &function, const instruction &instruction);
            static std::optional<std::string> check_target(const bytecode_function &function, const block_target &target);

        public:
            /// Returns the first error. Can be used for every function, also if nothing in it has been checked yet.
            static std::optional<verification_error> find_error(const bytecode_function &function);
    };
} // shade

#endif //SHADE_BLOCK_VERIFIER_HPP
