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

        bool operator==(const function_signature &) const = default;
    };
} // shade

#endif //SHADE_FUNCTION_SIGNATURE_HPP
