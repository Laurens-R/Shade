//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_ZERO_VALUE_REPLACER_HPP
#define SHADE_ZERO_VALUE_REPLACER_HPP

#include <shared/bytecode/bytecode_number.hpp>

#include "../../meta/source_position.hpp"
#include "../temporary_places.hpp"

namespace shade {
    class function_context;
    struct type_expression;
    struct variable_definition;

    /// Gives a variable of a module its zero value, if a function can already have given it another one that must be released. The variable can be larger than the stack, so there is never a complete copy of it.
    /// See /docs/compiler/code-generation/objects-and-ownership.md#variables-of-modules.
    class zero_value_replacer {
        private:
            function_context &p_context;
            source_position p_position;
            temporary_places p_temporaries;

            void replace(const type_expression &type, register_number address);
            void replace_array(const type_expression &type, register_number address);
            void replace_fields(const type_expression &type, register_number address);

            void replace_default_value(const variable_definition &field, register_number address);

            /// For a value without an array, through a temporary place.
            void replace_value(const type_expression &type, register_number address);

        public:
            /// The position is that of the release of the old values.
            zero_value_replacer(function_context &context, const source_position &position);

            /// The value at the address must be complete. The type has no constructor or destructor of its own, because no function can use such a variable before its declaration.
            void emit(const type_expression &type, register_number address);
    };
} // shade

#endif //SHADE_ZERO_VALUE_REPLACER_HPP
