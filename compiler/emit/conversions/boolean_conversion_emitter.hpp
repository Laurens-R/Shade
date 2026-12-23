//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_BOOLEAN_CONVERSION_EMITTER_HPP
#define SHADE_BOOLEAN_CONVERSION_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct type_expression;

    /// Emits a conversion from a number to a `bool`, or from a `bool` to a number. See /docs/compiler/code-generation/translation.md#conversions.
    class boolean_conversion_emitter {
        private:
            function_context &p_context;

        public:
            explicit boolean_conversion_emitter(function_context &context);

            register_number convert(register_number value, const type_expression &from, const type_expression &to);
    };
} // shade

#endif //SHADE_BOOLEAN_CONVERSION_EMITTER_HPP
