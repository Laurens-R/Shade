//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_STRUCT_DESCRIPTION_VERIFIER_HPP
#define SHADE_STRUCT_DESCRIPTION_VERIFIER_HPP

#include <optional>
#include <string>
#include <string_view>

#include "bytecode_number.hpp"
#include "bytecode_program.hpp"
#include "function_signature.hpp"
#include "struct_description.hpp"

namespace shade {
    /// Checks the functions with which the host creates and releases a struct, because it calls them without any other check. See /docs/compiler/code-generation/objects-and-ownership.md#in-the-bytecode.
    class struct_description_verifier {
        private:
            static std::optional<std::string> check_function(const bytecode_program &program, function_number function, const function_signature &signature, std::string_view name);
            static std::optional<std::string> check_constructor(const bytecode_program &program, const constructor_description &constructor);
            static std::optional<std::string> check_struct(const bytecode_program &program, const struct_description &type);
            static std::optional<std::string> check_release_functions(const bytecode_program &program);

        public:
            /// Returns the first error in the structs of the program, and in the functions that release them.
            [[nodiscard]] static std::optional<std::string> find_error(const bytecode_program &program);
    };
} // shade

#endif //SHADE_STRUCT_DESCRIPTION_VERIFIER_HPP
