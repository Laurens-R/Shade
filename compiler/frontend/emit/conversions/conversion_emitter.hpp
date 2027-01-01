//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CONVERSION_EMITTER_HPP
#define SHADE_CONVERSION_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;
    struct type_expression;

    /// Chooses the class for a conversion, by the kinds of the two types. See /docs/compiler/code-generation/translation.md#conversions.
    class conversion_emitter {
        private:
            function_context &p_context;

            /// Between a SIMD value with integers and one with floating-point numbers.
            register_number convert_elements(register_number value, const type_expression &from, const type_expression &to);

        public:
            explicit conversion_emitter(function_context &context);

            register_number emit(const ast_node &node);

            /// Gives the value itself if both types are stored in the same way.
            register_number convert(register_number value, const type_expression &from, const type_expression &to);
    };
} // shade

#endif //SHADE_CONVERSION_EMITTER_HPP
