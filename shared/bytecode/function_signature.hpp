//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FUNCTION_SIGNATURE_HPP
#define SHADE_FUNCTION_SIGNATURE_HPP

#include <vector>

#include "bytecode_type.hpp"

namespace shade {
    struct function_signature {
        std::vector<bytecode_type> parameters{};
        /// At most two: a value of 16 bytes is in two registers.
        std::vector<bytecode_type> results{};
        /// Whether there is an object parameter: an `address` after all others. See /docs/compiler/code-generation/functions-as-values.md#the-object-parameter.
        bool has_object = false;

        /// The types of everything that a call passes: the parameters, and the object if there is one.
        [[nodiscard]] std::vector<bytecode_type> get_argument_types() const {
            auto types = parameters;

            if (has_object) {
                types.push_back(bytecode_type::address);
            }

            return types;
        }

        bool operator==(const function_signature &) const = default;
    };
} // shade

#endif //SHADE_FUNCTION_SIGNATURE_HPP
