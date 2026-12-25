//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_HOST_FUNCTION_VERIFIER_HPP
#define SHADE_HOST_FUNCTION_VERIFIER_HPP

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "bytecode_program.hpp"
#include "bytecode_type.hpp"
#include "function_declaration.hpp"
#include "function_signature.hpp"

namespace shade {
    /// Checks whether the registers of a function of the host, or of one that the host can call, fit the types of its declaration. The host reads and writes them by its declaration, without any other check. See /docs/compiler/code-generation/external-functions.md#in-the-bytecode.
    class host_function_verifier {
        private:
            /// The registers for a value of this type. Empty if the type does not exist.
            static std::optional<std::vector<bytecode_type>> find_registers(const bytecode_program &program, std::string_view type);
            /// Whether the value itself is in memory, so that a function gets the address for its result.
            static bool is_in_memory(const bytecode_program &program, std::string_view type);

            /// The function gets these registers before those of its parameters.
            static std::optional<std::string> check_signature(const bytecode_program &program, const function_declaration &declaration, const function_signature &signature, std::vector<bytecode_type> first_registers = {}, bool has_object = false);

        public:
            /// Whether the host can use a function value: in a declaration, a field or a constructor, at any depth. It can then own one, so the program must have the functions that release it.
            [[nodiscard]] static bool uses_function_value(const bytecode_program &program);

            /// Returns the first error in the functions of the host, the functions that it can call, the constructors, and the functions for its function types. Empty if all are correct. The declarations must be checked before.
            [[nodiscard]] static std::optional<std::string> find_error(const bytecode_program &program);
    };
} // shade

#endif //SHADE_HOST_FUNCTION_VERIFIER_HPP
