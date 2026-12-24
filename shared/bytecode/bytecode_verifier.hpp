//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_BYTECODE_VERIFIER_HPP
#define SHADE_BYTECODE_VERIFIER_HPP

#include <optional>
#include <string>

#include "bytecode_function.hpp"
#include "bytecode_program.hpp"

namespace shade {
    /// Checks whether bytecode is correct. An error is always a mistake in the compiler. See /docs/compiler/code-generation/bytecode.md#verification.
    class bytecode_verifier {
        public:
            /// Returns the first error in the function, with the block and instruction where it is. Empty if the function is correct.
            static std::optional<std::string> find_error(const bytecode_program &program, const bytecode_function &function);

            /// Checks whether the start function and the end function exist, and can be called without values. Empty if they are correct, or if there are none.
            static std::optional<std::string> find_entry_function_error(const bytecode_program &program);

            /// Checks everything that the bytecode says about functions outside it, and about the functions that the host can call.
            static std::optional<std::string> find_declaration_error(const bytecode_program &program);

            /// Returns the first error in the program, with the name of the function.
            static std::optional<std::string> find_error(const bytecode_program &program);
    };
} // shade

#endif //SHADE_BYTECODE_VERIFIER_HPP
