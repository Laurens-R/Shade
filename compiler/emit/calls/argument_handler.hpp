//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_ARGUMENT_HANDLER_HPP
#define SHADE_ARGUMENT_HANDLER_HPP

#include <functional>
#include <optional>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    struct ast_node;
    struct type_expression;

    /// An argument that has just been calculated.
    struct emitted_argument {
        const ast_node &node;
        /// The type of the parameter.
        const type_expression &type;
        /// The registers of the argument: one, or two for a reference or function value.
        std::vector<register_number> registers;
        /// Only for a struct or fixed array: the place of the copy for the function.
        std::optional<slot_number> slot;
    };

    /// Is called directly after each argument of a call. Can be empty.
    using argument_handler = std::function<void(const emitted_argument &)>;
} // shade

#endif //SHADE_ARGUMENT_HANDLER_HPP
