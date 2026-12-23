//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_INSTRUCTION_VERIFIER_HPP
#define SHADE_INSTRUCTION_VERIFIER_HPP

#include <optional>
#include <span>
#include <string>

#include "bytecode_function.hpp"
#include "bytecode_number.hpp"
#include "typed_instruction.hpp"

namespace shade {
    /// Checks one instruction: everything that it refers to exists, and it has the types that its domain requires. See /docs/compiler/code-generation/bytecode.md#verification.
    class instruction_verifier {
        private:
            static std::optional<std::string> check_operands(const typed_instruction &instruction);
            static std::optional<std::string> check_results(const typed_instruction &instruction);
            static std::optional<std::string> check_reference(const typed_instruction &instruction);
            static std::optional<std::string> check_position(const typed_instruction &instruction);

        public:
            static bool do_registers_exist(const bytecode_function &function, std::span<const register_number> registers);

            /// Returns the first error, without the place of the instruction. Its targets are checked by `block_verifier`.
            static std::optional<std::string> find_error(const typed_instruction &instruction);
    };
} // shade

#endif //SHADE_INSTRUCTION_VERIFIER_HPP
