//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_EMITTED_VALUE_HPP
#define SHADE_EMITTED_VALUE_HPP

#include <optional>

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    /// The result of an expression.
    struct emitted_value {
        /// Empty for a call to a function without a return type.
        std::optional<register_number> value;
    };
} // shade

#endif //SHADE_EMITTED_VALUE_HPP
