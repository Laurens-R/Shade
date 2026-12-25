//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_EMITTED_FUNCTION_HPP
#define SHADE_EMITTED_FUNCTION_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    /// The two registers of a function value. See /docs/compiler/function-values.md#the-value.
    struct emitted_function {
        /// The call address. Null if there is no function.
        register_number address{};
        /// The address of the struct of a lambda. Null for every other function.
        register_number object{};
    };
} // shade

#endif //SHADE_EMITTED_FUNCTION_HPP
