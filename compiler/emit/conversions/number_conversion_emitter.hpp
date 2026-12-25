//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_NUMBER_CONVERSION_EMITTER_HPP
#define SHADE_NUMBER_CONVERSION_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct type_expression;

    /// Emits a conversion between two number types that are stored in a different way. See /docs/compiler/code-generation/translation.md#conversions.
    class number_conversion_emitter {
        private:
            function_context &p_context;

        public:
            explicit number_conversion_emitter(function_context &context);

            /// For an index, a size or a raw address: the integer as an `i64`, with the sign of its own type.
            register_number convert_to_i64(register_number value, const type_expression &from);

            register_number convert(register_number value, const type_expression &from, const type_expression &to);
    };
} // shade

#endif //SHADE_NUMBER_CONVERSION_EMITTER_HPP
