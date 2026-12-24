//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_C_TYPE_VERIFIER_HPP
#define SHADE_C_TYPE_VERIFIER_HPP

#include <cstddef>
#include <optional>
#include <string>

#include "c_value_type.hpp"

namespace shade {
    /// Checks the types for C. See /docs/compiler/code-generation/external-functions.md#verification.
    class c_type_verifier {
        public:
            /// Returns the error if the description of a struct is not possible.
            static std::optional<std::string> find_error(const c_value_type &type);

            /// The number of values for the limit of a C function.
            static size_t get_value_count(const c_value_type &type);
    };
} // shade

#endif //SHADE_C_TYPE_VERIFIER_HPP
