//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_LOGICAL_EMITTER_HPP
#define SHADE_LOGICAL_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits `!`, `&&` and `||`. See /docs/compiler/code-generation/translation.md#expressions.
    class logical_emitter {
        private:
            function_context &p_context;

            /// Emits `&&` or `||`. If the left operand has the deciding value, that is the result and the right operand is skipped.
            register_number emit_binary(const ast_node &node, bool deciding_value);

        public:
            explicit logical_emitter(function_context &context);

            register_number emit(const ast_node &node);
    };
} // shade

#endif //SHADE_LOGICAL_EMITTER_HPP
