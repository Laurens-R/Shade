//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_EMITTED_VALUE_HPP
#define SHADE_EMITTED_VALUE_HPP

#include <optional>

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    /// The result of an expression or a call.
    struct emitted_value {
        /// Empty for a call to a function without a return type. For a struct or fixed array, the address of the memory that contains it.
        std::optional<register_number> value;
        /// Only for a reference that a call returns: the size of what it refers to. For a `string`, the length of its text in bytes. For a function value, the address of its object.
        std::optional<register_number> size;
    };
} // shade

#endif //SHADE_EMITTED_VALUE_HPP
