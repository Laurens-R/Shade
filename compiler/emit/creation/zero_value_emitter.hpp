//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_ZERO_VALUE_EMITTER_HPP
#define SHADE_ZERO_VALUE_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct type_expression;

    /// Emits the value of a variable without an initial value. See /docs/language/variables.md#zero-value.
    class zero_value_emitter {
        private:
            function_context &p_context;

        public:
            explicit zero_value_emitter(function_context &context);

            register_number emit(const type_expression &type);
    };
} // shade

#endif //SHADE_ZERO_VALUE_EMITTER_HPP
