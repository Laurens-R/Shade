//
// Created by Laurens Ruijtenberg on 22/12/2026.
//

#ifndef SHADE_FOUND_VARIABLE_HPP
#define SHADE_FOUND_VARIABLE_HPP

#include <cstddef>

#include <shared/utils/cstring.hpp>

#include "../../ast/variable_identity.hpp"
#include "../../meta/type_expression.hpp"
#include "../../meta/variable_definition.hpp"

namespace shade {
    enum class variable_place {
        /// Also a variable of a module, and something that a lambda has captured.
        direct,
        /// A variable or parameter of the code around a lambda.
        around_lambda,
        /// A field of the struct that contains the code.
        field
    };

    /// The result of looking up a name: a local variable, parameter, field or variable of a module.
    struct found_variable {
        cstring name;
        /// Empty if the type is unknown.
        type_expression *type;
        /// Only set for a variable of a module without an error in its declaration.
        const variable_definition *module_variable = nullptr;
        /// The variable certainly has no value before this token. Zero if that is not known, or does not matter.
        size_t declaration_end_token_index = 0;
        /// The local variable or variable of a module. Empty for a parameter or field.
        variable_definition *definition = nullptr;
        variable_place place = variable_place::direct;
        variable_identity identity;

        /// The type is empty if it is not known yet, because it must still be inferred or depends on a generic parameter.
        static found_variable create(variable_definition &variable);

        [[nodiscard]] bool is_constant() const;

        /// Whether this is a variable of a module itself, and not of a block in one of its statements.
        [[nodiscard]] bool is_in_module() const;
    };
} // shade

#endif //SHADE_FOUND_VARIABLE_HPP
