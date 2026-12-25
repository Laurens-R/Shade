//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_EXPRESSION_EMITTER_HPP
#define SHADE_EXPRESSION_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

#include "emitted_value.hpp"

namespace shade {
    class function_context;
    struct ast_node;

    /// Chooses the class for an expression that gives a value. See /docs/compiler/code-generation/translation.md#expressions.
    class expression_emitter {
        private:
            function_context &p_context;

            emitted_value emit_operation(const ast_node &node);

            /// The value of a call or `? :`. If that is a reference, the value that it refers to.
            emitted_value emit_result(const ast_node &node);

        public:
            explicit expression_emitter(function_context &context);

            /// The text of a `string` is only read, and is not counted for the one that uses it.
            emitted_value emit(const ast_node &node);

            /// For an expression that must give a value. For a struct or fixed array, this is its address.
            register_number emit_register(const ast_node &node);
    };
} // shade

#endif //SHADE_EXPRESSION_EMITTER_HPP
