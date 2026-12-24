//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_EXTERNAL_FUNCTION_VERIFIER_HPP
#define SHADE_EXTERNAL_FUNCTION_VERIFIER_HPP

#include <optional>
#include <string>

#include "external_function.hpp"

namespace shade {
    /// Checks what the bytecode says about an external function. See /docs/compiler/code-generation/external-functions.md#verification.
    class external_function_verifier {
        private:
            static std::optional<std::string> check_signature(const external_function &function);
            static std::optional<std::string> check_libraries(const external_function &function);

        public:
            /// Returns the first error. Empty if the function is correct.
            static std::optional<std::string> find_error(const external_function &function);
    };
} // shade

#endif //SHADE_EXTERNAL_FUNCTION_VERIFIER_HPP
