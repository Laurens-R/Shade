//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_C_SIGNATURE_HPP
#define SHADE_C_SIGNATURE_HPP

#include <optional>
#include <vector>

#include "c_value_type.hpp"

namespace shade {
    struct c_signature {
        std::vector<c_value_type> parameters{};
        std::optional<c_value_type> result{};
        /// Whether a call can have more arguments than there are parameters.
        bool has_variable_arguments = false;

        /// Whether the first parameter in the bytecode is the address where the result must be stored.
        [[nodiscard]] bool has_result_in_memory() const {
            return result && result->is_struct();
        }

        bool operator==(const c_signature &) const = default;
    };
} // shade

#endif //SHADE_C_SIGNATURE_HPP
