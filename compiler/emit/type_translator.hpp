//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_TYPE_TRANSLATOR_HPP
#define SHADE_TYPE_TRANSLATOR_HPP

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_signature.hpp>

namespace shade {
    struct function_definition;
    struct type_expression;

    /// Tells how a type of Shade is stored in the bytecode. See /docs/compiler/code-generation/bytecode.md#types.
    class type_translator {
        public:
            /// The type of the register that has the value. Throws for a type that is not supported yet.
            static bytecode_type get_type(const type_expression &type);

            /// Whether the values are read as signed integers. A register does not contain that itself.
            static bool is_signed(const type_expression &type);

            static function_signature get_signature(const function_definition &function);
    };
} // shade

#endif //SHADE_TYPE_TRANSLATOR_HPP
