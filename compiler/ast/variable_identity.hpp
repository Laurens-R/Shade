//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_VARIABLE_IDENTITY_HPP
#define SHADE_VARIABLE_IDENTITY_HPP

#include <cstddef>

namespace shade {
    struct module_definition;

    enum class variable_kind {
        /// The node is not a variable, or it is not known which one it is. Also for a constant around a lambda, because it is not a variable of the lambda itself.
        none,
        parameter,
        local,
        /// Also something that a lambda has captured.
        field,
        /// Also a variable in a block of a module-level statement.
        module
    };

    /// Which variable a node refers to. The name is not enough: two blocks after each other can both have an `x`.
    struct variable_identity {
        variable_kind kind = variable_kind::none;
        /// The place in `arguments` or `variables` of the function, `fields` of the struct, or `variables` of the module.
        size_t index = 0;
        /// Only for a variable of a module.
        const module_definition *related_module = nullptr;

        static constexpr variable_identity create_field(const size_t field_index) {
            return {.kind = variable_kind::field, .index = field_index};
        }

        bool operator==(const variable_identity &) const = default;
    };
} // shade

#endif //SHADE_VARIABLE_IDENTITY_HPP
