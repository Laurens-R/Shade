//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_REFERENCE_CONVERSION_EMITTER_HPP
#define SHADE_REFERENCE_CONVERSION_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;
    struct type_expression;

    /// Emits the conversion of a `ref`, `ptr` or function value to `bool`: whether it refers to something.
    class reference_conversion_emitter {
        private:
            function_context &p_context;

        public:
            explicit reference_conversion_emitter(function_context &context);

            /// False for a `ref` to a value that can be converted itself, because that value then counts.
            static bool uses_address(const type_expression &from, const type_expression &to);

            register_number emit(const ast_node &operand);
    };
} // shade

#endif //SHADE_REFERENCE_CONVERSION_EMITTER_HPP
